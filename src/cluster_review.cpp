#include "cluster_review.hpp"
#include "profiles.hpp"
#include "github_session.hpp"
#include <cstdio>
#include <cstring>
namespace devops {
bool ClusterReview::configure(const std::string& host,unsigned port){
    clear();
    if(host.empty()||!valid_host(host)||!port||port>65535)return false;
    endpoint_="https://"+host+":"+std::to_string(port);
    return true;
}
bool ClusterReview::set_token(const char* t,size_t n){
    cancel();reset_result();wipe_bytes(token_.data(),token_.size());
    if(endpoint_.empty()||!t||!n||n>max_token)return false;
    for(size_t i=0;i<n;++i){
        char c=t[i];
        if(!(c>='a'&&c<='z')&&!(c>='A'&&c<='Z')&&!(c>='0'&&c<='9')&&c!='-'&&c!='_'&&c!='.'&&c!='~'&&c!='+'&&c!='/'&&c!='=')return false;
    }
    std::memcpy(token_.data(),t,n);return true;
}
void ClusterReview::wipe_token(){wipe_bytes(token_.data(),token_.size());}
void ClusterReview::cleanup(){
    if(attached_)curl_multi_remove_handle(multi_,easy_);
    attached_=false;
    if(easy_)curl_easy_cleanup(easy_);
    if(multi_)curl_multi_cleanup(multi_);
    if(headers_)curl_slist_free_all(headers_);
    easy_=nullptr;multi_=nullptr;headers_=nullptr;
    if(!body_.empty())wipe_bytes(body_.data(),body_.size());
    body_.clear();payload_.clear();
}
void ClusterReview::finish(AccessDecision d){cleanup();state_.decision=d;}
void ClusterReview::cancel(){if(active())finish(AccessDecision::Failed);}
void ClusterReview::reset_result(){if(!active())state_={};}
void ClusterReview::clear(){cleanup();wipe_bytes(token_.data(),token_.size());endpoint_.clear();state_={};}
size_t ClusterReview::receive(char* p,size_t n,size_t count,void* context){
    auto& b=static_cast<ClusterReview*>(context)->body_;
    if(n&&count>(32768-b.size())/n)return 0;
    b.append(p,n*count);return n*count;
}
void ClusterReview::start(const AccessQuery& q,const char* ca){
    if(active())return;
    state_={};payload_=review_payload(q);
    if(endpoint_.empty()||!has_token()||payload_.empty()){finish(AccessDecision::Failed);return;}
    FILE* f=ca?std::fopen(ca,"rb"):nullptr;
    if(!f){finish(AccessDecision::Unavailable);return;}
    bool nonempty=std::fgetc(f)!=EOF;std::fclose(f);
    const auto* info=curl_version_info(CURLVERSION_NOW);
    if(!nonempty||!info||!(info->features&CURL_VERSION_SSL)||!(info->features&CURL_VERSION_ASYNCHDNS)){finish(AccessDecision::Unavailable);return;}
    easy_=curl_easy_init();multi_=curl_multi_init();
    if(!easy_||!multi_){finish(AccessDecision::Failed);return;}
    headers_=curl_slist_append(nullptr,"Content-Type: application/json");
    if(!headers_){finish(AccessDecision::Failed);return;}
    auto* h=curl_slist_append(headers_,"Accept: application/json");
    if(!h){finish(AccessDecision::Failed);return;}headers_=h;
    std::string url=endpoint_+"/apis/authorization.k8s.io/v1/selfsubjectaccessreviews";
    CURLcode rc=CURLE_OK;
    auto opt=[&](CURLoption k,auto v){if(rc==CURLE_OK)rc=curl_easy_setopt(easy_,k,v);};
    opt(CURLOPT_URL,url.c_str());opt(CURLOPT_POST,1L);
    opt(CURLOPT_POSTFIELDS,payload_.c_str());opt(CURLOPT_POSTFIELDSIZE,long(payload_.size()));
    opt(CURLOPT_HTTPHEADER,headers_);opt(CURLOPT_USERAGENT,"DevOpsNX2/0.2.0");
    opt(CURLOPT_HTTPAUTH,long(CURLAUTH_BEARER));opt(CURLOPT_XOAUTH2_BEARER,token_.data());
    opt(CURLOPT_VERBOSE,0L);opt(CURLOPT_SSL_VERIFYPEER,1L);opt(CURLOPT_SSL_VERIFYHOST,2L);
    opt(CURLOPT_SSLVERSION,CURL_SSLVERSION_TLSv1_2);opt(CURLOPT_CAINFO,ca);
    opt(CURLOPT_FOLLOWLOCATION,0L);opt(CURLOPT_PROXY,"");opt(CURLOPT_NETRC,long(CURL_NETRC_IGNORED));
    opt(CURLOPT_CONNECTTIMEOUT_MS,5000L);opt(CURLOPT_TIMEOUT_MS,10000L);opt(CURLOPT_NOSIGNAL,1L);
    opt(CURLOPT_WRITEFUNCTION,receive);opt(CURLOPT_WRITEDATA,this);
    if(rc!=CURLE_OK||curl_multi_add_handle(multi_,easy_)!=CURLM_OK){finish(AccessDecision::Failed);return;}
    attached_=true;state_.decision=AccessDecision::Checking;
}
void ClusterReview::tick(){
    if(!active())return;
    int running=0;auto rc=curl_multi_perform(multi_,&running);
    if(rc==CURLM_CALL_MULTI_PERFORM)return;
    if(rc!=CURLM_OK){finish(AccessDecision::Failed);return;}
    int pending=0;
    while(auto* msg=curl_multi_info_read(multi_,&pending)){
        if(msg->msg!=CURLMSG_DONE)continue;
        curl_easy_getinfo(easy_,CURLINFO_RESPONSE_CODE,&state_.http);
        auto d=msg->data.result==CURLE_OK?parse_review(state_.http,body_):AccessDecision::Failed;
        finish(d);return;
    }
    if(!running)finish(AccessDecision::Failed);
}
}
