#pragma once
#include "cluster_access.hpp"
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
    void remove_token(){cancel();reset_result();wipe_token();}
    bool has_token()const{return token_[0]!=0;}
    const std::string& endpoint()const{return endpoint_;}
    const ClusterAccessState& state()const{return state_;}
    bool active()const{return state_.decision==AccessDecision::Checking;}
    void start(const AccessQuery&,const char* ca);
    void tick();
    void cancel();
    void reset_result();
    void clear();
private:
    void wipe_token();
    void finish(AccessDecision);
    void cleanup();
    static size_t receive(char*,size_t,size_t,void*);
    std::array<char,max_token+1> token_{};
    std::string endpoint_,body_,payload_;
    ClusterAccessState state_{};
    CURL* easy_=nullptr;
    CURLM* multi_=nullptr;
    curl_slist* headers_=nullptr;
    bool attached_=false;
};
}
