#include "cluster_detail.hpp"
#include <cassert>
#include <iostream>
using namespace devops;
int main(){
    LiveQuery q{"demo-dev",ResourceKind::Pods,false,true};
    assert(detail_path(q,"demo-api-123")=="/api/v1/namespaces/demo-dev/pods/demo-api-123?includeObject=None");
    assert(detail_path(q,"foo/bar").empty());
    assert(detail_path(q,"foo?x=1").empty());
    q.projects=true;assert(detail_path(q,"demo").empty());q.projects=false;
    auto table=[](std::string cols,std::string row){return std::string(R"({"apiVersion":"meta.k8s.io/v1","kind":"Table","columnDefinitions":)")+cols+R"(,"rows":)"+row+"}";};
    std::vector<DetailField> fields;
    auto cols=R"([{"name":"Name","type":"string"},{"name":"Ready","type":"string"},{"name":"Restarts","type":"integer"}])";
    assert(parse_resource_table(q,"demo",table(cols,R"([{"cells":["demo","2/2",0],"object":null}])"),fields));
    assert(fields.size()==3&&fields[1].value=="2/2"&&fields[2].value=="0");
    assert(!parse_resource_table(q,"other",table(cols,R"([{"cells":["demo","2/2",0]}])"),fields));
    assert(!parse_resource_table(q,"demo",table(cols,R"([{"cells":["demo","2/2",0],"object":{"kind":"Pod"}}])"),fields));
    assert(!parse_resource_table(q,"demo",table(cols,R"([{"cells":["demo","2/2",0]},{"cells":["demo","0/2",9]}])"),fields));
    assert(!parse_resource_table(q,"demo",table(cols,R"([{"cells":["demo","2/2"]}])"),fields));
    assert(!parse_resource_table(q,"demo",R"({"kind":"Pod","apiVersion":"v1","metadata":{"name":"demo"}})",fields));
    q.kind=ResourceKind::Secrets;
    auto secret_cols=R"([{"name":"Name"},{"name":"Type"},{"name":"Data"},{"name":"Unknown"}])";
    assert(parse_resource_table(q,"demo",table(secret_cols,R"([{"cells":["demo","Opaque",2,"fictional-ignored"]}])"),fields));
    assert(fields.size()==3&&fields[2].value=="2");
    assert(!parse_resource_table(q,"demo",table(secret_cols,R"([{"cells":["demo","Opaque","fictional-value","ignored"]}])"),fields));
    assert(!parse_resource_table(q,"demo",table(secret_cols,R"([{"cells":["demo","Opaque",2,"ignored"],"object":{"data":{"fictional":"value"}}}])"),fields));
    std::cout<<"Named table detail: paths, identity, field selection, no embedded objects and scalar checks passed\n";
}
