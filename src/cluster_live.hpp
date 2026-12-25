#pragma once
#include "cluster_snapshot.hpp"
#include <string>
#include <vector>
namespace devops {
enum class LivePhase { Idle, Loading, Ready, Unauthorized, Forbidden, Unsupported, Expired, Failed };
struct LiveQuery {
    std::string space;
    ResourceKind kind=ResourceKind::Pods;
    bool projects=false,openshift=false;
};
struct LivePage {
    std::vector<std::string> names;
    std::string continuation;
};
struct LiveState {
    LivePhase phase=LivePhase::Idle;
    long http=0;
    LivePage page;
    unsigned number=0;
};
constexpr size_t live_page_size=50,live_body_limit=256*1024;
// Local page filter: never changes the request or searches beyond the received page.
std::vector<std::string> live_visible_names(const LiveState&,const std::string& filter);
bool same_live_query(const LiveQuery&,const LiveQuery&);
std::string live_path(const LiveQuery&,const std::string& continuation={});
bool parse_live_page(const LiveQuery&,const std::string&,LivePage&);
LivePhase live_http_phase(long);
const char* live_message(LivePhase);
}
