#include "cluster_live.hpp"
#include <cassert>
#include <iostream>
using namespace devops;
int main(){
    LiveQuery q{"demo-dev",ResourceKind::Pods,false,true};
    assert(live_path(q)=="/api/v1/namespaces/demo-dev/pods?limit=50");
    assert(live_path(q,"x&y=1").find("x%26y%3D1")!=std::string::npos);
    q.space="../bad";assert(live_path(q).empty());q.space="demo-dev";
    q.kind=ResourceKind::Routes;assert(live_path(q).find("/apis/route.openshift.io/v1/")==0);
    q.projects=true;assert(live_path(q)=="/apis/project.openshift.io/v1/projects?limit=50");
    q.openshift=false;assert(live_path(q)=="/api/v1/namespaces?limit=50");
    q.projects=false;q.kind=ResourceKind::Secrets;
    auto wrap=[](std::string items){return std::string(R"({"kind":"PartialObjectMetadataList","apiVersion":"meta.k8s.io/v1","metadata":{"continue":"abc"},"items":)")+items+"}";};
    LivePage p;
    assert(parse_live_page(q,wrap(R"([{"metadata":{"name":"fake-secret","namespace":"demo-dev"}}])"),p)&&p.names.size()==1&&p.continuation=="abc");
    assert(!parse_live_page(q,wrap(R"([{"metadata":{"name":"fake-secret","namespace":"other"}}])"),p));
    assert(!parse_live_page(q,wrap(R"([{"metadata":{"name":"fake-secret","namespace":"demo-dev"},"data":{"fake":"test"}}])"),p));
    assert(!parse_live_page(q,R"({"kind":"SecretList","apiVersion":"v1","items":[]})",p));
    assert(parse_live_page(q,wrap("[]"),p)&&p.names.empty());
    q.projects=true;
    assert(parse_live_page(q,wrap(R"([{"kind":"PartialObjectMetadata","apiVersion":"meta.k8s.io/v1","metadata":{"name":"demo-dev"}}])"),p));
    assert(!parse_live_page(q,wrap(R"([{"metadata":{"name":"bad/name"}}])"),p));
    assert(live_http_phase(403)==LivePhase::Forbidden&&live_http_phase(406)==LivePhase::Unsupported&&live_http_phase(410)==LivePhase::Expired);
    std::cout<<"Live metadata list: scoped paths, page cursors, strict partial objects and status fixtures passed\n";
}
