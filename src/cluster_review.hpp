#pragma once
#include "cluster_access.hpp"
#include "cluster_live.hpp"
#include "cluster_detail.hpp"
#include <array>
#include <curl/curl.h>
namespace devops {
class ClusterReview {
public:
    static constexpr size_t max_token=4096;
    ClusterReview()=default;
    ~ClusterReview(){clear();}
    ClusterReview(const ClusterReview&)=delete;
    ClusterReview& operator=(const ClusterReview&)=delete;
    bool configure(const std::string& host,unsigned port);
    bool set_token(const char*,size_t);
    void remove_token(){cancel();reset_result();reset_live();wipe_token();}
    bool has_token()const{return token_[0]!=0;}
    const std::string& endpoint()const{return endpoint_;}
    const ClusterAccessState& state()const{return state_;}
    bool active()const{return state_.decision==AccessDecision::Checking||live_.phase==LivePhase::Loading||detail_.phase==LivePhase::Loading;}
    void start(const AccessQuery&,const char* ca);
    void start_live(const LiveQuery&,const char* ca,bool next=false);
    const LiveState& live()const{return live_;}
    void reset_live();
    void start_detail(const LiveQuery&,const std::string& name,const char* ca);
    const DetailState& resource_detail()const{return detail_;}
    void reset_detail();
    void tick();
    void cancel();
    void reset_result();
    void clear();
private:
    void wipe_token();
    void begin(const std::string& url,const char* ca);
    void finish_live(LivePhase);
    void finish_detail(LivePhase);
    void finish(AccessDecision);
    void cleanup();
    static size_t receive(char*,size_t,size_t,void*);
    std::array<char,max_token+1> token_{};
    std::string endpoint_,body_,payload_;
    ClusterAccessState state_{};
    LiveState live_{};
    DetailState detail_{};
    LiveQuery detail_query_{};
    bool detail_mode_=false;
    LiveQuery query_{};
    bool listing_=false;unsigned requested_page_=1;
    CURL* easy_=nullptr;
    CURLM* multi_=nullptr;
    curl_slist* headers_=nullptr;
    bool attached_=false;
};
}
