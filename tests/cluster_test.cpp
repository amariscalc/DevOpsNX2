#include "cluster_snapshot.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace devops;
int main(int argc,char** argv){
    assert(argc==2);
    auto demo=demo_cluster();assert(demo.demo&&demo.namespaces.size()==3&&demo.items.size()==14);
    ClusterBrowser b;b.replace(demo);assert(b.current_namespace()=="demo-dev"&&b.rows().size()==4);
    b.move(-1);assert(b.selected()==3);b.move(1);assert(b.selected()==0);
    b.move_kind(1);assert(b.kind()==ResourceKind::Deployments&&b.rows().size()==3);
    b.move_namespace(1);assert(b.current_namespace()=="demo-pre"&&b.rows().size()==1);
    b.move_kind(1);assert(b.rows().empty()&&b.selected()==0);b.move(1);assert(b.selected()==0);
    const std::string valid="DEVOPSNX2_CLUSTER_V1\nN\tproject\nP\tproject\tweb-1\tRunning\t1\t1\nD\tproject\tweb\t3\t2\nS\tproject\tweb\tClusterIP\t2\n";
    ClusterSnapshot s;std::string note;assert(parse_cluster_snapshot(valid,s,note));assert(!s.demo&&s.items.size()==3&&s.items[1].status=="Ready");
    for(const auto& bad:{std::string("wrong\n"),valid+"N\tproject\n",valid+"P\tproject\tweb-1\tRunning\t1\t1\n",valid+"P\tother\tweb\tRunning\t1\t1\n",valid+"P\tproject\tbad\tRunning\t2\t1\n",valid+"P\tproject\tbad\tInvalid\t1\t1\n",valid+"SECRET\tproject\tweb\tfoo\tbar\n",std::string(cluster_snapshot_limit+1,'x')}){
        assert(!parse_cluster_snapshot(bad,s,note)&&s.items.size()==3);
    }
    {std::ofstream f(argv[1]);f<<valid;}
    ClusterSnapshot loaded;assert(load_cluster_snapshot(argv[1],loaded,note)&&loaded.items.size()==3);
    assert(!load_cluster_snapshot(std::string(argv[1])+".missing",loaded,note)&&loaded.items.size()==3);
    b.replace({});assert(b.current_namespace().empty()&&b.rows().empty());b.move(1);b.move_namespace(1);assert(b.selected()==0);
    std::cout<<"Cluster snapshot validation, file loading and browsing checks passed\n";
}
