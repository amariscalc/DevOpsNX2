#include "github_lookup.hpp"
#include <cstdio>
namespace devops {
namespace {
bool alnum(char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');}
std::string lower(std::string s){for(char& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
struct Json {
    const std::string& s; size_t p=0;
    void ws(){while(p<s.size()&&(s[p]==' '||s[p]=='\t'||s[p]=='\r'||s[p]=='\n'))++p;}
    bool token(char c){ws();if(p==s.size()||s[p]!=c)return false;++p;return true;}
    bool literal(const char* v){ws();std::string t(v);if(s.compare(p,t.size(),t)!=0)return false;p+=t.size();return true;}
    bool string(std::string& out){
        out.clear();if(!token('"'))return false;
        while(p<s.size()){
            char c=s[p++];if(c=='"')return true;
            if(static_cast<unsigned char>(c)<32)return false;
            if(c=='\\'){
                if(p==s.size())return false;
                c=s[p++];
                if(c=='u'){
                    unsigned cp=0;
                    for(int i=0;i<4;++i){
                        if(p==s.size())return false;
                        char h=s[p++];unsigned n=h>='0'&&h<='9'?h-'0':h>='a'&&h<='f'?h-'a'+10:h>='A'&&h<='F'?h-'A'+10:16;
                        if(n==16)return false;
                        cp=cp*16+n;
                    }
                    c=cp>=32&&cp<=126?char(cp):'?';
                }else if(c=='n'||c=='r'||c=='t'||c=='b'||c=='f')c=' ';
                else if(c!='"'&&c!='\\'&&c!='/')return false;
            }
            if(out.size()<1024)out+=c;
        }
        return false;
    }
    bool number(std::string& out){
        ws();size_t begin=p;
        if(p<s.size()&&s[p]=='-')++p;
        if(p==s.size()||s[p]<'0'||s[p]>'9')return false;
        if(s[p]=='0')++p;else while(p<s.size()&&s[p]>='0'&&s[p]<='9')++p;
        auto digits=[&](){size_t b=p;while(p<s.size()&&s[p]>='0'&&s[p]<='9')++p;return p>b;};
        if(p<s.size()&&s[p]=='.'){++p;if(!digits())return false;}
        if(p<s.size()&&(s[p]=='e'||s[p]=='E')){++p;if(p<s.size()&&(s[p]=='+'||s[p]=='-'))++p;if(!digits())return false;}
        out=s.substr(begin,p-begin);return true;
    }
    bool skip(unsigned depth=0){
        ws();if(depth>32||p==s.size())return false;std::string v;
        if(s[p]=='"')return string(v);
        if(s[p]=='{'||s[p]=='['){
            bool obj=s[p++]=='{';char end=obj?'}':']';
            if(token(end))return true;
            do{if(obj&&(!string(v)||!token(':')))return false;if(!skip(depth+1))return false;if(token(end))return true;}while(token(','));
            return false;
        }
        return literal("null")||literal("true")||literal("false")||number(v);
    }
};
}
bool valid_repo_target(const std::string& s){
    auto slash=s.find('/');
    if(slash==std::string::npos||slash==0||slash>39||s.size()-slash-1<1||s.size()-slash-1>100)return false;
    for(size_t i=0;i<s.size();++i){
        if(i==slash)continue;
        if(!alnum(s[i])&&s[i]!='-'&&(i<slash||(s[i]!='_'&&s[i]!='.')))return false;
    }
    return alnum(s.front())&&alnum(s[slash-1])&&s.substr(slash+1)!="."&&s.substr(slash+1)!="..";
}
bool parse_repo(const std::string& body,const std::string& target,RepositoryInfo& out){
    if(body.size()>131072||!valid_repo_target(target))return false;
    Json j{body};RepositoryInfo r;unsigned seen=0;bool public_repo=false;
    if(!j.token('{'))return false;
    do{
        std::string key;if(!j.string(key)||!j.token(':'))return false;
        std::string* fields[]={&r.name,&r.description,&r.branch,&r.language,&r.stars,&r.forks,&r.issues};
        const char* names[]={"full_name","description","default_branch","language","stargazers_count","forks_count","open_issues_count","private"};
        unsigned i=0;while(i<8&&key!=names[i])++i;
        if(i==8){if(!j.skip())return false;continue;}
        if(seen&(1u<<i))return false;
        seen|=1u<<i;
        if(i==7){if(j.literal("false"))public_repo=true;else if(!j.literal("true"))return false;}
        else if(i<4){if((i==1||i==3)&&j.literal("null"))*fields[i]="";else if(!j.string(*fields[i]))return false;}
        else {if(!j.number(*fields[i])||fields[i]->empty()||fields[i]->size()>15||fields[i]->find_first_not_of("0123456789")!=std::string::npos)return false;}
    }while(j.token(','));
    if(!j.token('}'))return false;
    j.ws();if(j.p!=body.size()||seen!=255||!public_repo||lower(r.name)!=lower(target)||r.branch.empty())return false;
    out=std::move(r);return true;
}
void GitHubLookup::reset(){
    if(attached_)curl_multi_remove_handle(multi_,easy_);
    attached_=false;
    if(easy_)curl_easy_cleanup(easy_);
    if(multi_)curl_multi_cleanup(multi_);
    if(headers_)curl_slist_free_all(headers_);
    easy_=nullptr;multi_=nullptr;headers_=nullptr;body_.clear();target_.clear();state_.busy=false;
}
void GitHubLookup::fail(const std::string& msg){state_.message=msg;reset();}
size_t GitHubLookup::receive(char* data,size_t size,size_t count,void* self){
    auto& body=static_cast<GitHubLookup*>(self)->body_;
    if(size&&count>(131072-body.size())/size)return 0;
    body.append(data,size*count);return size*count;
}
void GitHubLookup::start(const std::string& target,const char* ca){
    if(active())return;
    state_={};
    if(!valid_repo_target(target)){fail("Enter a valid public owner/repository identifier.");return;}
    FILE* f=ca?std::fopen(ca,"rb"):nullptr;
    if(!f){fail("CA bundle unavailable. No request sent.");return;}
    bool nonempty=std::fgetc(f)!=EOF;std::fclose(f);
    const auto* info=curl_version_info(CURLVERSION_NOW);
    if(!nonempty||!info||!(info->features&CURL_VERSION_SSL)||!(info->features&CURL_VERSION_ASYNCHDNS)){fail("Verified HTTPS with async DNS is required.");return;}
    easy_=curl_easy_init();multi_=curl_multi_init();
    if(!easy_||!multi_){fail("Cannot initialize HTTPS.");return;}
    headers_=curl_slist_append(nullptr,"Accept: application/vnd.github+json");
    if(!headers_){fail("Cannot initialize headers.");return;}
    auto* h=curl_slist_append(headers_,"X-GitHub-Api-Version: 2022-11-28");
    if(!h){fail("Cannot initialize headers.");return;}headers_=h;
    target_=target;std::string url="https://api.github.com/repos/"+target;
    CURLcode rc=CURLE_OK;
    auto opt=[&](CURLoption k,auto v){if(rc==CURLE_OK)rc=curl_easy_setopt(easy_,k,v);};
    opt(CURLOPT_URL,url.c_str());opt(CURLOPT_HTTPGET,1L);
    opt(CURLOPT_USERAGENT,"DevOpsNX2/0.1.3");opt(CURLOPT_HTTPHEADER,headers_);
    opt(CURLOPT_SSL_VERIFYPEER,1L);opt(CURLOPT_SSL_VERIFYHOST,2L);opt(CURLOPT_SSLVERSION,CURL_SSLVERSION_TLSv1_2);
    opt(CURLOPT_CAINFO,ca);opt(CURLOPT_FOLLOWLOCATION,0L);opt(CURLOPT_PROXY,"");opt(CURLOPT_NETRC,long(CURL_NETRC_IGNORED));
    opt(CURLOPT_CONNECTTIMEOUT_MS,5000L);opt(CURLOPT_TIMEOUT_MS,10000L);opt(CURLOPT_NOSIGNAL,1L);
    opt(CURLOPT_WRITEFUNCTION,receive);opt(CURLOPT_WRITEDATA,this);
    if(rc!=CURLE_OK||curl_multi_add_handle(multi_,easy_)!=CURLM_OK){fail("HTTPS configuration failed.");return;}
    attached_=true;state_.busy=true;state_.message="Requesting public repository metadata...";
}
void GitHubLookup::tick(){
    if(!active())return;
    int running=0;auto rc=curl_multi_perform(multi_,&running);
    if(rc==CURLM_CALL_MULTI_PERFORM)return;
    if(rc!=CURLM_OK){fail("HTTPS event loop failed.");return;}
    int pending=0;
    while(auto* msg=curl_multi_info_read(multi_,&pending)){
        if(msg->msg!=CURLMSG_DONE)continue;
        curl_easy_getinfo(easy_,CURLINFO_RESPONSE_CODE,&state_.status);
        if(msg->data.result!=CURLE_OK){fail(std::string("HTTPS failed: ")+curl_easy_strerror(msg->data.result));return;}
        if(state_.status!=200){fail(state_.status==404?"Public repository not found.":state_.status==403||state_.status==429?"Access denied or public API rate limit.":"Unexpected HTTP response.");return;}
        if(!parse_repo(body_,target_,state_.repo)){fail("Unexpected repository metadata.");return;}
        state_.complete=true;state_.message="Public metadata received over verified HTTPS.";reset();return;
    }
    if(!running)fail("HTTPS ended without a response.");
}
void GitHubLookup::cancel(){if(active())fail("Request cancelled.");}
}
