#pragma once
#include "cluster_snapshot.hpp"
#include <string>
namespace devops {
enum class AccessVerb { List, Get, Create, Update, Delete };
enum class AccessDecision { Idle, Checking, Allowed, NotAllowed, Unauthenticated, ReviewForbidden, Unavailable, Failed };
struct AccessQuery {
    std::string space;
    ResourceKind kind=ResourceKind::Pods;
    AccessVerb verb=AccessVerb::List;
};
struct ClusterAccessState {
    AccessDecision decision=AccessDecision::Idle;
    long http=0;
};
const char* access_resource(ResourceKind);
const char* access_verb(AccessVerb);
const char* access_message(AccessDecision);
bool valid_access_namespace(const std::string&);
std::string review_payload(const AccessQuery&);
AccessDecision parse_review(long status,const std::string& body);
}
