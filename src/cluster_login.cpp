#include "cluster_login.hpp"
#include "cluster_review.hpp"
#include "cloud_connection.hpp"
#include "profiles.hpp"
#include "github_session.hpp"
#include "json_lite.hpp"
#include <cstdio>
#include <algorithm>
#include <cstring>
namespace devops {
namespace {
void wipe(std::string& s){if(!s.empty())wipe_bytes(s.data(),s.size());s.clear();}
bool alnum(char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');}
bool printable(const std::string& s,size_t max){if(s.empty()||s.size()>max)return false;for(unsigned char c:s)if(c<33||c>126)return false;return true;}
std::string encode(const std::string& s){
    std::string out;const char* hex="0123456789ABCDEF";
    for(unsigned char c:s){if(alnum(char(c))||c=='-'||c=='_'||c=='.'||c=='~')out+=char(c);else{out+='%';out+=hex[c>>4];out+=hex[c&15];}}
    return out;
}
bool positive(detail::Json& j,unsigned& n){
    std::string v;if(!j.number(v)||v.empty()||v.size()>5||v.find_first_not_of("0123456789")!=std::string::npos)return false;
    n=static_cast<unsigned>(std::stoul(v));return n>0;
}
std::string lower(std::string s){for(char& c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
}
std::string login_origin(const std::string& url){
    if(url.compare(0,8,"https://")||url.size()>512)return {};
    size_t slash=url.find('/',8);std::string host=url.substr(8,slash==std::string::npos?std::string::npos:slash-8);
    auto colon=host.find(':');std::string name=host.substr(0,colon);
    if(name.empty()||!valid_host(name))return {};
    if(colon!=std::string::npos){auto p=host.substr(colon+1);if(p.empty()||p.size()>5||p.find_first_not_of("0123456789")!=std::string::npos||std::stoul(p)==0||std::stoul(p)>65535)return {};}
    if(slash!=std::string::npos){
        for(size_t i=slash;i<url.size();++i){char c=url[i];if(!alnum(c)&&c!='/'&&c!='-'&&c!='_'&&c!='.'&&c!='~')return {};}
        if(url.find("/../")!=std::string::npos||url.find("/./")!=std::string::npos||url.compare(url.size()-std::min<size_t>(3,url.size()),3,"/..")==0)return {};
    }
    return "https://"+host;
}
bool valid_login_url(const std::string& url){return !login_origin(url).empty();}
bool valid_login_token(const char* p,size_t n){
    if(!p||!n||n>ClusterReview::max_token)return false;
    for(size_t i=0;i<n;++i){char c=p[i];if(!alnum(c)&&c!='-'&&c!='_'&&c!='.'&&c!='~'&&c!='+'&&c!='/'&&c!='=')return false;}
    return true;
}
bool parse_oauth_redirect(const std::string& loc,const std::string& origin,std::string& token){
    const std::string prefix=origin+"/oauth/token/implicit#";
    if(origin.empty()||login_origin(origin)!=origin||loc.compare(0,prefix.size(),prefix)||loc.size()>8192)return false;
    std::string candidate;bool seen=false,bearer=false;
    for(size_t i=prefix.size();i<loc.size();){
        auto end=loc.find('&',i);if(end==std::string::npos)end=loc.size();
        auto eq=loc.find('=',i);if(eq==std::string::npos||eq>=end){wipe(candidate);return false;}
        auto key=loc.substr(i,eq-i);
        if(key=="access_token"){if(seen){wipe(candidate);return false;}seen=true;candidate=loc.substr(eq+1,end-eq-1);}
        else if(key=="token_type"){if(bearer||lower(loc.substr(eq+1,end-eq-1))!="bearer"){wipe(candidate);return false;}bearer=true;}
        else if(key=="error"){wipe(candidate);return false;}
        i=end+1;
    }
    if(!seen||!bearer||!valid_login_token(candidate.data(),candidate.size())){wipe(candidate);return false;}
    wipe(token);token.swap(candidate);return true;
}
bool parse_device_grant(const std::string& body,DeviceGrant& out){
    if(body.size()>32768)return false;
    detail::Json j{body};DeviceGrant d;unsigned seen=0;
    if(!j.token('{'))return false;
    bool ok=true;
    do{
        std::string k;if(!j.string(k)||!j.token(':')){ok=false;break;}
        const char* keys[]={"device_code","user_code","verification_uri","expires_in","interval"};
        unsigned i=0;while(i<5&&k!=keys[i])++i;
        if(i==5){if(!j.skip()){ok=false;break;}continue;}
        if(seen&(1u<<i)){ok=false;break;}seen|=1u<<i;
        if(i<3){std::string* values[]={&d.device_code,&d.user_code,&d.verification_uri};if(!j.string(*values[i],4096,true)){ok=false;break;}}
        else if(!positive(j,i==3?d.expires:d.interval)){ok=false;break;}
    }while(j.token(','));
    ok=ok&&j.token('}');j.ws();
    ok=ok&&j.p==body.size()&&(seen&15)==15&&printable(d.device_code,4096)&&printable(d.user_code,32)&&valid_login_url(d.verification_uri)&&d.expires<=1800&&d.interval<=120;
    if(ok){wipe(out.device_code);out=std::move(d);}else wipe(d.device_code);
    return ok;
}
bool parse_azure_device_grant(const std::string& body,DeviceGrant& out){
    DeviceGrant candidate;
    bool ok=parse_device_grant(body,candidate)&&azure_verification_uri(candidate.verification_uri)&&
        std::all_of(candidate.user_code.begin(),candidate.user_code.end(),[](char c){return alnum(c)||c=='-';});
    if(ok){wipe(out.device_code);wipe(out.user_code);out=std::move(candidate);}
    else {wipe(candidate.device_code);wipe(candidate.user_code);}
    return ok;
}
DeviceResult parse_device_token(const std::string& body,bool id,std::string& token){
    if(body.size()>32768)return DeviceResult::Failed;
    detail::Json j{body};std::string candidate,error,type;unsigned seen=0;
    if(!j.token('{'))return DeviceResult::Failed;
    bool ok=true;
    do{
        std::string k;if(!j.string(k)||!j.token(':')){ok=false;break;}
        unsigned i=k==(id?"id_token":"access_token")?1:k=="error"?2:k=="token_type"?4:0;
        if(!i){if(!j.skip()){ok=false;break;}continue;}
        if(seen&i){ok=false;break;}seen|=i;
        if(!j.string(i==1?candidate:i==2?error:type,4096,true)){ok=false;break;}
    }while(j.token(','));
    ok=ok&&j.token('}');j.ws();ok=ok&&j.p==body.size();
    DeviceResult r=DeviceResult::Failed;
    if(ok&&!(seen&1)&&error=="authorization_pending")r=DeviceResult::Pending;
    else if(ok&&!(seen&1)&&error=="slow_down")r=DeviceResult::Slow;
    else if(ok&&!(seen&2)&&(seen&1)&&lower(type)=="bearer"&&valid_login_token(candidate.data(),candidate.size())){wipe(token);token.swap(candidate);r=DeviceResult::Token;}
    wipe(candidate);return r;
}
bool ClusterLogin::busy()const{return view_.phase==LoginPhase::Probing||view_.phase==LoginPhase::SigningIn||view_.phase==LoginPhase::DeviceStarting||view_.phase==LoginPhase::DevicePolling||view_.phase==LoginPhase::AzureReading;}
void ClusterLogin::cleanup_request(){
    if(attached_)curl_multi_remove_handle(multi_,easy_);
    attached_=false;if(easy_)curl_easy_cleanup(easy_);if(multi_)curl_multi_cleanup(multi_);if(headers_)curl_slist_free_all(headers_);
    easy_=nullptr;multi_=nullptr;headers_=nullptr;wipe(body_);wipe(location_);wipe(payload_);basic_=location_seen_=false;
}
void ClusterLogin::clear_grant(){wipe(grant_.device_code);wipe(grant_.user_code);grant_={};wipe(view_.user_code);view_.verification_uri.clear();token_endpoint_.clear();client_.clear();}
void ClusterLogin::clear(){cleanup_request();clear_grant();username_.clear();view_={};azure_check_=false;wipe(azure_token_);azure_view_={};}
void ClusterLogin::select(LoginMethod m){clear();view_.method=m;}
void ClusterLogin::cancel(){auto m=view_.method;select(m);view_.message="Sign-in cancelled.";}
void ClusterLogin::fail(const char* message){cleanup_request();clear_grant();username_.clear();wipe(azure_token_);azure_view_={};view_.phase=LoginPhase::Failed;view_.message=message;}
size_t ClusterLogin::receive(char* p,size_t n,size_t count,void* context){
    auto* self=static_cast<ClusterLogin*>(context);auto& b=self->body_;
    const size_t limit=self->view_.phase==LoginPhase::AzureReading?128*1024:32768;
    if(b.size()>limit||(n&&count>(limit-b.size())/n))return 0;
    b.append(p,n*count);return n*count;
}
size_t ClusterLogin::header(char* p,size_t n,size_t count,void* context){
    auto* a=static_cast<ClusterLogin*>(context);
    if(n&&count>8192/n)return 0;
    std::string line(p,n*count);
    if(line.compare(0,5,"HTTP/")==0){a->basic_=a->location_seen_=false;wipe(a->location_);}
    auto colon=line.find(':');
    if(colon!=std::string::npos){
        auto key=lower(line.substr(0,colon));auto start=line.find_first_not_of(" \t",colon+1);auto end=line.find_last_not_of("\r\n \t");
        if(start!=std::string::npos&&end!=std::string::npos&&end>=start){
            if(key=="location"){if(a->location_seen_){wipe(line);return 0;}a->location_seen_=true;a->location_=line.substr(start,end-start+1);}
            else if(key=="www-authenticate"){auto v=lower(line.substr(start,end-start+1));if(v=="basic"||v.compare(0,6,"basic ")==0)a->basic_=true;}
        }
    }
    wipe(line);return n*count;
}
void ClusterLogin::begin(const std::string& url,const char* ca,LoginPhase phase,const std::string& post,const char* password,bool arm_read){
    cleanup_request();
    FILE* f=ca?std::fopen(ca,"rb"):nullptr;
    if(!f){fail("CA bundle unavailable; no sign-in request sent.");return;}
    bool nonempty=std::fgetc(f)!=EOF;std::fclose(f);
    const auto* info=curl_version_info(CURLVERSION_NOW);
    if(!nonempty||!info||!(info->features&CURL_VERSION_SSL)||!(info->features&CURL_VERSION_ASYNCHDNS)){fail("Verified asynchronous HTTPS unavailable.");return;}
    easy_=curl_easy_init();multi_=curl_multi_init();
    if(!easy_||!multi_){fail("Unable to initialize login.");return;}
    headers_=curl_slist_append(nullptr,"Accept: application/json");
    if(!headers_){fail("Unable to initialize login headers.");return;}
    auto* h=curl_slist_append(headers_,post.empty()?"X-CSRF-Token: 1":"Content-Type: application/x-www-form-urlencoded");
    if(!h){fail("Unable to initialize login headers.");return;}headers_=h;
    CURLcode rc=CURLE_OK;auto opt=[&](CURLoption k,auto v){if(rc==CURLE_OK)rc=curl_easy_setopt(easy_,k,v);};
    opt(CURLOPT_URL,url.c_str());opt(CURLOPT_HTTPHEADER,headers_);opt(CURLOPT_USERAGENT,"DevOpsNX2/0.3.1");
    if(!post.empty()){payload_=post;opt(CURLOPT_POST,1L);opt(CURLOPT_POSTFIELDS,payload_.c_str());opt(CURLOPT_POSTFIELDSIZE,long(payload_.size()));}
    else opt(CURLOPT_HTTPGET,1L);
    if(arm_read){opt(CURLOPT_HTTPAUTH,long(CURLAUTH_BEARER));opt(CURLOPT_XOAUTH2_BEARER,azure_token_.c_str());}
    if(password){opt(CURLOPT_HTTPAUTH,long(CURLAUTH_BASIC));opt(CURLOPT_USERNAME,username_.c_str());opt(CURLOPT_PASSWORD,password);}
    opt(CURLOPT_SSL_VERIFYPEER,1L);opt(CURLOPT_SSL_VERIFYHOST,2L);opt(CURLOPT_SSLVERSION,CURL_SSLVERSION_TLSv1_2);opt(CURLOPT_CAINFO,ca);
    opt(CURLOPT_FOLLOWLOCATION,0L);opt(CURLOPT_PROXY,"");opt(CURLOPT_NETRC,long(CURL_NETRC_IGNORED));opt(CURLOPT_VERBOSE,0L);
    opt(CURLOPT_CONNECTTIMEOUT_MS,5000L);opt(CURLOPT_TIMEOUT_MS,10000L);opt(CURLOPT_NOSIGNAL,1L);
    opt(CURLOPT_WRITEFUNCTION,receive);opt(CURLOPT_WRITEDATA,this);opt(CURLOPT_HEADERFUNCTION,header);opt(CURLOPT_HEADERDATA,this);
    if(rc!=CURLE_OK||curl_multi_add_handle(multi_,easy_)!=CURLM_OK){fail("Unable to configure login request.");return;}
    attached_=true;view_.phase=phase;view_.message="Contacting the selected identity provider...";
}
void ClusterLogin::password_probe(const std::string& origin,const std::string& user,const char* ca){
    select(LoginMethod::Password);
    if(login_origin(origin)!=origin||origin.empty()||!printable(user,128)||user.find(':')!=std::string::npos){fail("Invalid OAuth origin or username.");return;}
    view_.authority=origin;username_=user;
    begin(origin+"/oauth/authorize?client_id=openshift-challenging-client&response_type=token",ca,LoginPhase::Probing);
}
void ClusterLogin::password_submit(const char* password,size_t n,const char* ca){
    if(view_.phase!=LoginPhase::PasswordRequired||!password||!n||n>256||std::strlen(password)!=n){fail("Password not accepted.");return;}
    begin(view_.authority+"/oauth/authorize?client_id=openshift-challenging-client&response_type=token",ca,LoginPhase::SigningIn,{},password);
}
void ClusterLogin::device_start(const std::string& authorization,const std::string& token_endpoint,const std::string& client,const std::string& scope,bool id,const char* ca){
    select(LoginMethod::Device);
    auto origin=login_origin(authorization);
    if(origin.empty()||origin!=login_origin(token_endpoint)||authorization==origin||token_endpoint==origin||!printable(client,128)||scope.empty()||scope.size()>256){fail("Invalid device configuration or mismatched origins.");return;}
    for(unsigned char c:scope)if(c<32||c>126){fail("Invalid device scope.");return;}
    view_.authority=origin;token_endpoint_=token_endpoint;client_=client;id_token_=id;
    begin(authorization,ca,LoginPhase::DeviceStarting,"client_id="+encode(client)+"&scope="+encode(scope));
}
void ClusterLogin::device_poll(const char* ca){
    if(view_.phase!=LoginPhase::DeviceWaiting)return;
    auto now=Clock::now();
    if(now>=expiry_){fail("Device code expired; start again.");return;}
    if(now<next_poll_){view_.message="Wait for the provider's polling interval.";return;}
    std::string post="grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Adevice_code&client_id="+encode(client_)+"&device_code="+encode(grant_.device_code);
    begin(token_endpoint_,ca,LoginPhase::DevicePolling,post);wipe(post);
}
void ClusterLogin::azure_check_start(const CloudConnection& cfg,const char* ca){
    select(LoginMethod::Device);
    const auto endpoints=azure_device_endpoints(cfg);
    if(!endpoints.valid()){fail("Configure an approved Azure tenant and client ID first.");return;}
    // Request just the delegated ARM permission; never request offline_access.
    device_start(endpoints.authorization,endpoints.token,cfg.client,
                 "https://management.azure.com/user_impersonation",false,ca);
    if(busy())azure_check_=true;
}
void ClusterLogin::tick(ClusterReview& review){
    if(azure_check_){fail("Wrong sign-in context.");return;}
    tick_impl(&review);
}
void ClusterLogin::azure_move(int delta){
    if(azure_view_.rows.empty())return;
    if(delta<0&&azure_view_.selected) --azure_view_.selected;
    else if(delta>0&&azure_view_.selected+1<azure_view_.rows.size())++azure_view_.selected;
}
void ClusterLogin::azure_read_group(const std::string& subscription,const std::string& group,const char* ca){
    if(!azure_check_||view_.phase!=LoginPhase::Ready)return;
    azure_view_={};
    if(azure_token_.empty()||Clock::now()>=azure_expiry_){fail("Azure session expired. Sign in again.");return;}
    const auto url=azure_group_url(subscription,group);
    if(url.empty()){azure_view_.notice="Enter a valid subscription GUID and resource group.";return;}
    begin(url,ca,LoginPhase::AzureReading,{},nullptr,true);
}
void ClusterLogin::tick_azure_check(){
    if(!azure_check_)return;
    if(!azure_token_.empty()&&Clock::now()>=azure_expiry_){fail("Azure session expired. Sign in again.");return;}
    tick_impl(nullptr);
}
void ClusterLogin::tick_impl(ClusterReview* review){
    if((view_.phase==LoginPhase::DeviceWaiting||view_.phase==LoginPhase::DevicePolling)&&Clock::now()>=expiry_){fail("Device code expired; start again.");return;}
    if(!busy())return;
    int running=0;auto rc=curl_multi_perform(multi_,&running);
    if(rc==CURLM_CALL_MULTI_PERFORM)return;
    if(rc!=CURLM_OK){fail("Login request failed.");return;}
    int pending=0;
    while(auto* msg=curl_multi_info_read(multi_,&pending)){
        if(msg->msg!=CURLMSG_DONE)continue;
        long status=0;curl_easy_getinfo(easy_,CURLINFO_RESPONSE_CODE,&status);
        if(msg->data.result!=CURLE_OK){fail("Verified HTTPS login failed.");return;}
        if(view_.phase==LoginPhase::AzureReading){
            if(status==401){fail("Azure session rejected. Sign in again.");return;}
            if(status==200&&parse_azure_resource_page(body_,azure_view_)){}
            else {azure_view_={};azure_view_.notice=status==403?"Azure RBAC denied this request.":status==404?"Resource group not found or inaccessible.":status==429?"Azure throttled the request. Retry manually.":"Azure request failed or exceeded page limit.";}
            cleanup_request();view_.phase=LoginPhase::Ready;view_.message="Temporary Azure read session.";return;
        }else if(view_.phase==LoginPhase::Probing){
            if(status==401&&basic_){cleanup_request();view_.phase=LoginPhase::PasswordRequired;view_.message="Basic challenge confirmed. Press A to enter password.";}
            else fail("Direct password challenge unavailable. Use SSO or token.");
        }else if(view_.phase==LoginPhase::SigningIn){
            std::string token;
            bool ok=status==302&&parse_oauth_redirect(location_,view_.authority,token)&&review&&review->set_token(token.data(),token.size());
            wipe(token);if(!ok){fail("Password login rejected or unsupported. Use approved SSO.");return;}
            cleanup_request();username_.clear();view_.phase=LoginPhase::Ready;view_.message="Session acquired; cluster authorization not yet checked.";
        }else if(view_.phase==LoginPhase::DeviceStarting){
            if(status!=200||!(azure_check_?parse_azure_device_grant(body_,grant_):parse_device_grant(body_,grant_))){
                fail("Device authorization unavailable or invalid verification page.");return;
            }
            cleanup_request();auto now=Clock::now();expiry_=now+std::chrono::seconds(grant_.expires);next_poll_=now+std::chrono::seconds(grant_.interval);
            view_.verification_uri=grant_.verification_uri;view_.user_code=grant_.user_code;view_.phase=LoginPhase::DeviceWaiting;
            view_.message="Open the verification site on your phone. Confirm only your own code.";
        }else{
            std::string token;auto result=parse_device_token(body_,id_token_,token);
            if(status==200&&result==DeviceResult::Token&&
               (azure_check_|| (review&&review->set_token(token.data(),token.size())))){
                if(azure_check_){
                    const auto lifetime=azure_token_lifetime(body_);
                    if(!lifetime){wipe(token);fail("Invalid or missing Azure session expiry.");return;}
                    wipe(azure_token_);azure_token_.swap(token);
                    azure_expiry_=Clock::now()+std::chrono::seconds(lifetime);
                }
                wipe(token);cleanup_request();clear_grant();view_.phase=LoginPhase::Ready;
                view_.message=azure_check_?"Temporary Azure read session; resource authorization is checked by ARM.":
                    "Session acquired; cluster authorization not yet checked.";
            }else{
                wipe(token);
                if(status==400&&(result==DeviceResult::Pending||result==DeviceResult::Slow)){
                    cleanup_request();if(result==DeviceResult::Slow)grant_.interval+=5;next_poll_=Clock::now()+std::chrono::seconds(grant_.interval);
                    view_.phase=LoginPhase::DeviceWaiting;view_.message="Authorization pending. Finish on your phone and press A after waiting.";
                }else{fail("Device login rejected, expired or unsupported.");return;}
            }
        }
        return;
    }
    if(!running)fail("Login ended without a response.");
}
}
