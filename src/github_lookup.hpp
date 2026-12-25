#pragma once
#include "github_state.hpp"
#include "github_session.hpp"
#include <curl/curl.h>
namespace devops {
class GitHubLookup {
public:
    ~GitHubLookup(){ reset(); }
    GitHubLookup()=default;
    GitHubLookup(const GitHubLookup&)=delete;
    GitHubLookup& operator=(const GitHubLookup&)=delete;
    void start(const std::string& target,const char* ca,GitHubView view=GitHubView::Repository,const std::string& run_id={},const GitHubSession* session=nullptr);
    void tick();
    void cancel();
    void clear(){ if(!active()) state_={}; }
    bool active() const { return state_.busy; }
    const GitHubState& state() const { return state_; }
private:
    void reset();
    void fail(const std::string&);
    static size_t receive(char*,size_t,size_t,void*);
    CURL* easy_=nullptr;
    CURLM* multi_=nullptr;
    curl_slist* headers_=nullptr;
    bool attached_=false,authenticated_=false;
    std::string body_,target_,run_id_;
    GitHubState state_;
    GitHubView view_=GitHubView::Repository;
};
}
