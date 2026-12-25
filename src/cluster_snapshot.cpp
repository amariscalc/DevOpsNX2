#include "cluster_snapshot.hpp"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <utility>
namespace devops {
namespace {
bool name_ok(const std::string& s,size_t max){
    if(s.empty()||s.size()>max)return false;
    auto alnum=[](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9');};
    size_t part=0;char prev=0;
    for(char c:s){
        if(c=='.'){if(!part||!alnum(prev))return false;part=0;}
        else{if((!alnum(c)&&c!='-')||(!part&&!alnum(c))||++part>63)return false;}
        prev=c;
    }
    return part&&alnum(prev);
}
bool namespace_ok(const std::string& s){return name_ok(s,63)&&s.find('.')==std::string::npos;}
bool number(const std::string& s,unsigned& n){
    if(s.empty()||s.size()>6||s.find_first_not_of("0123456789")!=std::string::npos)return false;
    n=0;for(char c:s)n=n*10+unsigned(c-'0');return true;
}
bool one_of(const std::string& s,std::initializer_list<const char*> names){return std::any_of(names.begin(),names.end(),[&](const char* n){return s==n;});}
std::vector<std::string> fields(const std::string& line){
    std::vector<std::string> f;size_t p=0;
    while(true){auto n=line.find('\t',p);f.push_back(line.substr(p,n==std::string::npos?n:n-p));if(n==std::string::npos)return f;p=n+1;}
}
size_t next_index(size_t p,size_t count,int delta){
    if(!count)return 0;
    return delta<0?(p+count-1)%count:(p+1)%count;
}
}
bool parse_cluster_snapshot(const std::string& data,ClusterSnapshot& out,std::string& notice){
    auto reject=[&](const char* msg){notice=msg;return false;};
    if(data.empty()||data.size()>cluster_snapshot_limit)return reject("Snapshot missing or exceeds 64 KiB.");
    std::istringstream input(data);std::string line;
    auto get=[&](){if(!std::getline(input,line))return false;if(!line.empty()&&line.back()=='\r')line.pop_back();return true;};
    if(!get()||line!="DEVOPSNX2_CLUSTER_V1")return reject("Invalid snapshot header.");
    ClusterSnapshot next;
    while(get()){
        if(line.empty()||line.size()>512)return reject("Invalid snapshot row.");
        auto f=fields(line);
        if(f.size()==2&&f[0]=="N"){
            if(!namespace_ok(f[1])||next.namespaces.size()>=32||std::find(next.namespaces.begin(),next.namespaces.end(),f[1])!=next.namespaces.end())return reject("Invalid or duplicate namespace.");
            next.namespaces.push_back(f[1]);continue;
        }
        if(f.size()<5||!namespace_ok(f[1])||!name_ok(f[2],253)||next.items.size()>=cluster_resource_limit)return reject("Invalid resource row or resource limit.");
        if(std::find(next.namespaces.begin(),next.namespaces.end(),f[1])==next.namespaces.end())return reject("Resource namespace is not declared.");
        ClusterResource r{ResourceKind::Pods,f[1],f[2],"",0,0};
        if(f[0]=="P"&&f.size()==6){
            r.kind=ResourceKind::Pods;r.status=f[3];
            if(!one_of(r.status,{"Pending","Running","Succeeded","Failed","Unknown"})||!number(f[4],r.ready)||!number(f[5],r.total)||r.ready>r.total)return reject("Invalid pod state.");
        }else if(f[0]=="D"&&f.size()==5){
            r.kind=ResourceKind::Deployments;
            if(!number(f[3],r.ready)||!number(f[4],r.total))return reject("Invalid deployment counts.");
            r.status=r.total==0?"Scaled to zero":r.ready>=r.total?"Ready":"Not ready";
        }else if(f[0]=="S"&&f.size()==5){
            r.kind=ResourceKind::Services;r.status=f[3];
            if(!one_of(r.status,{"ClusterIP","NodePort","LoadBalancer","ExternalName"})||!number(f[4],r.total))return reject("Invalid service summary.");
        }else return reject("Unknown snapshot row type.");
        for(const auto& item:next.items)if(item.kind==r.kind&&item.space==r.space&&item.name==r.name)return reject("Duplicate resource.");
        next.items.push_back(std::move(r));
    }
    if(next.namespaces.empty())return reject("No namespaces in snapshot.");
    out=std::move(next);notice="Local snapshot loaded. Not live.";return true;
}
bool load_cluster_snapshot(const std::string& path,ClusterSnapshot& out,std::string& notice){
    std::ifstream f(path,std::ios::binary);
    if(!f){notice="Snapshot not found on microSD.";return false;}
    std::string data;char block[4096];
    while(f.read(block,sizeof(block))||f.gcount()){
        if(data.size()+size_t(f.gcount())>cluster_snapshot_limit){notice="Snapshot exceeds 64 KiB.";return false;}
        data.append(block,size_t(f.gcount()));
    }
    if(!f.eof()||f.bad()){notice="Snapshot could not be read.";return false;}
    return parse_cluster_snapshot(data,out,notice);
}
ClusterSnapshot demo_cluster(){
    ClusterSnapshot s;std::string unused;
    parse_cluster_snapshot("DEVOPSNX2_CLUSTER_V1\nN\tdemo-dev\nN\tdemo-pre\nN\tdemo-prod\n"
      "P\tdemo-dev\tweb-65b4-c7d2\tRunning\t1\t1\nP\tdemo-dev\tapi-7f6b-d9j2\tRunning\t2\t2\nP\tdemo-dev\tworker-7d4a-t8x5\tPending\t0\t1\nP\tdemo-dev\tbatch-29k7\tSucceeded\t0\t1\n"
      "D\tdemo-dev\tweb\t1\t1\nD\tdemo-dev\tapi\t2\t2\nD\tdemo-dev\tworker\t0\t1\n"
      "S\tdemo-dev\tweb\tClusterIP\t1\nS\tdemo-dev\tapi\tClusterIP\t2\n"
      "P\tdemo-pre\tweb-6c8c-q4k7\tRunning\t1\t1\nD\tdemo-pre\tweb\t1\t1\n"
      "P\tdemo-prod\tapi-7f7f-b9r2\tRunning\t2\t2\nD\tdemo-prod\tapi\t2\t2\nS\tdemo-prod\tapi\tClusterIP\t1\n",s,unused);
    s.demo=true;return s;
}
void ClusterBrowser::replace(ClusterSnapshot next){snapshot_=std::move(next);namespace_=selected_=0;kind_=ResourceKind::Pods;}
void ClusterBrowser::move_namespace(int delta){namespace_=next_index(namespace_,snapshot_.namespaces.size(),delta);selected_=0;}
void ClusterBrowser::move_kind(int delta){kind_=static_cast<ResourceKind>(next_index(static_cast<size_t>(kind_),3,delta));selected_=0;}
void ClusterBrowser::move(int delta){selected_=next_index(selected_,rows().size(),delta);}
std::string ClusterBrowser::current_namespace() const{return namespace_<snapshot_.namespaces.size()?snapshot_.namespaces[namespace_]:std::string{};}
std::vector<const ClusterResource*> ClusterBrowser::rows() const{
    std::vector<const ClusterResource*> out;const auto ns=current_namespace();
    for(const auto& item:snapshot_.items)if(item.kind==kind_&&item.space==ns)out.push_back(&item);
    return out;
}
}
