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
    cancel();reset_result();reset_live();wipe_bytes(token_.data(),token_.size());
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
void ClusterReview::finish_live(LivePhase p){cleanup();live_.phase=p;}
void ClusterReview::finish_detail(LivePhase p){cleanup();detail_.phase=p;}
void ClusterReview::cancel(){if(active()){if(detail_mode_)finish_detail(LivePhase::Failed);else if(listing_)finish_live(LivePhase::Failed);else finish(AccessDecision::Failed);}}
void ClusterReview::reset_live(){if(!active()){live_={};reset_detail();}}
void ClusterReview::reset_detail(){if(!active()){detail_={};detail_query_={};}}
void ClusterReview::reset_result(){if(!active())state_={};}
void ClusterReview::clear(){cleanup();wipe_bytes(token_.data(),token_.size());endpoint_.clear();state_={};live_={};query_={};listing_=false;detail_={};detail_query_={};detail_mode_=false;}
size_t ClusterReview::receive(char* p,size_t n,size_t count,void* context){
    auto* review=static_cast<ClusterReview*>(context);auto& b=review->body_;
    const size_t limit=review->listing_?live_body_limit:32768;
    if(n&&count>(limit-b.size())/n)return 0;
    b.append(p,n*count);return n*count;
}
void ClusterReview::start(const AccessQuery& q,const char* ca){
    if(active())return;
    listing_=false;detail_mode_=false;state_={};payload_=review_payload(q);
    if(endpoint_.empty()||!has_token()||payload_.empty()){finish(AccessDecision::Failed);return;}
    begin(endpoint_+"/apis/authorization.k8s.io/v1/selfsubjectaccessreviews",ca);
}
void ClusterReview::start_live(const LiveQuery& q,const char* ca,bool next){
    if(active())return;
    if(next&&(live_.phase!=LivePhase::Ready||!same_live_query(q,query_)||live_.page.continuation.empty()))return;
    std::string path=live_path(q,next?live_.page.continuation:std::string{});
    requested_page_=next?live_.number+1:1;query_=q;live_={};detail_={};listing_=true;detail_mode_=false;
    if(endpoint_.empty()||!has_token()||path.empty()){finish_live(LivePhase::Failed);return;}
    begin(endpoint_+path,ca);
}
void ClusterReview::start_detail(const LiveQuery& q,const std::string& name,const char* ca){
    if(active())return;
    std::string path=detail_path(q,name);
    detail_={};detail_query_=q;detail_.name=name;listing_=true;detail_mode_=true;
    if(endpoint_.empty()||!has_token()||path.empty()){finish_detail(LivePhase::Failed);return;}
    begin(endpoint_+path,ca);
}
void ClusterReview::begin(const std::string& url,const char* ca){
    auto failed=[&](bool unavailable){if(detail_mode_)finish_detail(LivePhase::Failed);else if(listing_)finish_live(LivePhase::Failed);else finish(unavailable?AccessDecision::Unavailable:AccessDecision::Failed);};
    FILE* f=ca?std::fopen(ca,"rb"):nullptr;
    if(!f){failed(true);return;}
    bool nonempty=std::fgetc(f)!=EOF;std::fclose(f);
    const auto* info=curl_version_info(CURLVERSION_NOW);
    if(!nonempty||!info||!(info->features&CURL_VERSION_SSL)||!(info->features&CURL_VERSION_ASYNCHDNS)){failed(true);return;}
    easy_=curl_easy_init();multi_=curl_multi_init();
    if(!easy_||!multi_){failed(false);return;}
    headers_=curl_slist_append(nullptr,detail_mode_?"Accept: application/json;as=Table;g=meta.k8s.io;v=v1":listing_?"Accept: application/json;as=PartialObjectMetadataList;g=meta.k8s.io;v=v1":"Content-Type: application/json");
    if(!headers_){failed(false);return;}
    if(!listing_){auto* h=curl_slist_append(headers_,"Accept: application/json");
    if(!h){failed(false);return;}headers_=h;}
    CURLcode rc=CURLE_OK;
    auto opt=[&](CURLoption k,auto v){if(rc==CURLE_OK)rc=curl_easy_setopt(easy_,k,v);};
    opt(CURLOPT_URL,url.c_str());
    if(listing_)opt(CURLOPT_HTTPGET,1L);else{opt(CURLOPT_POST,1L);opt(CURLOPT_POSTFIELDS,payload_.c_str());opt(CURLOPT_POSTFIELDSIZE,long(payload_.size()));}
    opt(CURLOPT_HTTPHEADER,headers_);opt(CURLOPT_USERAGENT,"DevOpsNX2/0.3.0");
    opt(CURLOPT_HTTPAUTH,long(CURLAUTH_BEARER));opt(CURLOPT_XOAUTH2_BEARER,token_.data());
    opt(CURLOPT_VERBOSE,0L);opt(CURLOPT_SSL_VERIFYPEER,1L);opt(CURLOPT_SSL_VERIFYHOST,2L);
    opt(CURLOPT_SSLVERSION,CURL_SSLVERSION_TLSv1_2);opt(CURLOPT_CAINFO,ca);
    opt(CURLOPT_FOLLOWLOCATION,0L);opt(CURLOPT_PROXY,"");opt(CURLOPT_NETRC,long(CURL_NETRC_IGNORED));
    opt(CURLOPT_CONNECTTIMEOUT_MS,5000L);opt(CURLOPT_TIMEOUT_MS,10000L);opt(CURLOPT_NOSIGNAL,1L);
    opt(CURLOPT_WRITEFUNCTION,receive);opt(CURLOPT_WRITEDATA,this);
    if(rc!=CURLE_OK||curl_multi_add_handle(multi_,easy_)!=CURLM_OK){failed(false);return;}
    attached_=true;if(detail_mode_)detail_.phase=LivePhase::Loading;else if(listing_)live_.phase=LivePhase::Loading;else state_.decision=AccessDecision::Checking;
}
void ClusterReview::tick(){
    if(!active())return;
    int running=0;auto rc=curl_multi_perform(multi_,&running);
    if(rc==CURLM_CALL_MULTI_PERFORM)return;
    if(rc!=CURLM_OK){cancel();return;}
    int pending=0;
    while(auto* msg=curl_multi_info_read(multi_,&pending)){
        if(msg->msg!=CURLMSG_DONE)continue;
        if(detail_mode_){
            curl_easy_getinfo(easy_,CURLINFO_RESPONSE_CODE,&detail_.http);
            auto phase=msg->data.result==CURLE_OK?live_http_phase(detail_.http):LivePhase::Failed;
            if(phase==LivePhase::Ready&&!parse_resource_table(detail_query_,detail_.name,body_,detail_.fields))phase=LivePhase::Failed;
            finish_detail(phase);return;
        }
        if(listing_){
            curl_easy_getinfo(easy_,CURLINFO_RESPONSE_CODE,&live_.http);
            auto phase=msg->data.result==CURLE_OK?live_http_phase(live_.http):LivePhase::Failed;
            if(phase==LivePhase::Ready){if(!parse_live_page(query_,body_,live_.page))phase=LivePhase::Failed;else live_.number=requested_page_;}
            finish_live(phase);return;
        }
        curl_easy_getinfo(easy_,CURLINFO_RESPONSE_CODE,&state_.http);
        auto d=msg->data.result==CURLE_OK?parse_review(state_.http,body_):AccessDecision::Failed;
        finish(d);return;
    }
    if(!running)cancel();
}
}
