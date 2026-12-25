#include "cluster_review.hpp"
#include <cassert>
#include <iostream>
using namespace devops;
int main(){
    ClusterReview r;
    assert(!r.configure("example.invalid/path",443));
    assert(!r.configure("example.invalid",0));
    assert(r.configure("example.invalid",6443));
    assert(r.endpoint()=="https://example.invalid:6443");
    assert(!r.set_token("fake\nheader",11));
    assert(r.set_token("synthetic-token",15));
    assert(r.has_token());
    r.start({"demo-dev",ResourceKind::Pods,AccessVerb::List},nullptr);
    assert(r.state().decision==AccessDecision::Unavailable&&!r.active());
    assert(r.configure("other.example.invalid",443)&&!r.has_token());
    r.clear();assert(r.endpoint().empty()&&!r.has_token());
    std::cout<<"Cluster review transport: endpoint, RAM session and missing CA fixtures passed\n";
}
