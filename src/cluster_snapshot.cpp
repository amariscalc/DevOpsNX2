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
bool quantity(const std::string& s){
    if(s=="-")return true;
    if(s.empty()||s.size()>32)return false;
    size_t i=0;bool digit=false;
    while(i<s.size()&&s[i]>='0'&&s[i]<='9'){++i;digit=true;}
    if(i<s.size()&&s[i]=='.'){++i;while(i<s.size()&&s[i]>='0'&&s[i]<='9'){++i;digit=true;}}
    if(!digit)return false;
    const auto suffix=s.substr(i);
    if(suffix.empty()||suffix=="n"||suffix=="u"||suffix=="m"||suffix=="k"||suffix=="M"||suffix=="G"||suffix=="T"||suffix=="P"||suffix=="E"||suffix=="Ki"||suffix=="Mi"||suffix=="Gi"||suffix=="Ti"||suffix=="Pi"||suffix=="Ei")return true;
    if(suffix.size()<2||(suffix[0]!='e'&&suffix[0]!='E'))return false;
    size_t j=1;if(suffix[j]=='+'||suffix[j]=='-')++j;
    return j<suffix.size()&&suffix.find_first_not_of("0123456789",j)==std::string::npos;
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
    if(!get()||(line!="DEVOPSNX2_CLUSTER_V1"&&line!="DEVOPSNX2_CLUSTER_V2"))return reject("Invalid snapshot header.");
    const bool v2=line=="DEVOPSNX2_CLUSTER_V2";
    ClusterSnapshot next;
    while(get()){
        if(line.empty()||line.size()>512)return reject("Invalid snapshot row.");
        auto f=fields(line);
        if(f.size()==2&&f[0]=="N"){
            if(!namespace_ok(f[1])||next.namespaces.size()>=32||std::find(next.namespaces.begin(),next.namespaces.end(),f[1])!=next.namespaces.end())return reject("Invalid or duplicate namespace.");
            next.namespaces.push_back(f[1]);continue;
        }
        if(v2&&f.size()==4&&f[0]=="A"){
            if(std::find(next.namespaces.begin(),next.namespaces.end(),f[1])==next.namespaces.end())return reject("Unknown access namespace.");
            const std::string kinds[]={"P","D","S","R","V","C","E"};
            size_t k=0;while(k<cluster_kind_count&&f[2]!=kinds[k])++k;
            if(k==cluster_kind_count)return reject("Invalid access resource.");
            auto state=f[3]=="Listed"?ResourceAccess::Listed:f[3]=="Forbidden"?ResourceAccess::Forbidden:f[3]=="Unavailable"?ResourceAccess::Unavailable:ResourceAccess::Unknown;
            if(state==ResourceAccess::Unknown&&f[3]!="Unknown")return reject("Invalid access state.");
            for(const auto& a:next.access)if(a.space==f[1]&&a.kind==static_cast<ResourceKind>(k))return reject("Duplicate access state.");
            next.access.push_back({f[1],static_cast<ResourceKind>(k),state});continue;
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
        }else if(v2&&f[0]=="R"&&f.size()==7){
            r.kind=ResourceKind::Routes;r.status=f[3];r.detail=f[4];r.secondary=f[5];r.tertiary=f[6];
            if(!one_of(r.status,{"Admitted","Not admitted","Unknown"})||
               (r.detail!="-"&&!name_ok(r.detail,253))||(r.secondary!="-"&&!name_ok(r.secondary,63))||
               !one_of(r.tertiary,{"none","edge","reencrypt","passthrough","unknown"}))return reject("Invalid route metadata.");
        }else if(v2&&f[0]=="V"&&f.size()==7){
            r.kind=ResourceKind::PVCs;r.status=f[3];r.detail=f[4];r.secondary=f[5];r.tertiary=f[6];
            if(!one_of(r.status,{"Pending","Bound","Lost","Unknown"})||!quantity(r.detail)||!quantity(r.secondary)||
               (r.tertiary!="-"&&!name_ok(r.tertiary,253)))return reject("Invalid PVC metadata.");
        }else if(v2&&f[0]=="C"&&f.size()==5){
            r.kind=ResourceKind::ConfigMaps;r.status=f[3];r.detail=f[4];
            unsigned count=0;if(!one_of(r.status,{"Mutable","Immutable","Unknown"})||(r.detail!="-"&&!number(r.detail,count)))return reject("Invalid ConfigMap metadata.");
        }else if(v2&&f[0]=="E"&&f.size()==5){
            r.kind=ResourceKind::Secrets;r.status=f[3];r.detail=f[4];
            if(!one_of(r.status,{"Mutable","Immutable","Unknown"})||
               !one_of(r.detail,{"Opaque","kubernetes.io/service-account-token","kubernetes.io/dockercfg","kubernetes.io/dockerconfigjson","kubernetes.io/basic-auth","kubernetes.io/ssh-auth","kubernetes.io/tls","bootstrap.kubernetes.io/token","Custom","Unknown"}))return reject("Invalid Secret metadata.");
        }else return reject("Unknown snapshot row type.");
        for(const auto& item:next.items)if(item.kind==r.kind&&item.space==r.space&&item.name==r.name)return reject("Duplicate resource.");
        next.items.push_back(std::move(r));
    }
    for(const auto& r:next.items)
        for(const auto& a:next.access)
            if(r.space==a.space&&r.kind==a.kind&&(a.state==ResourceAccess::Forbidden||a.state==ResourceAccess::Unavailable))return reject("Items contradict access state.");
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
    parse_cluster_snapshot("DEVOPSNX2_CLUSTER_V2\nN\tdemo-dev\nN\tdemo-pre\nN\tdemo-prod\n"
      "P\tdemo-dev\tweb-65b4-c7d2\tRunning\t1\t1\nP\tdemo-dev\tapi-7f6b-d9j2\tRunning\t2\t2\nP\tdemo-dev\tworker-7d4a-t8x5\tPending\t0\t1\nP\tdemo-dev\tbatch-29k7\tSucceeded\t0\t1\n"
      "D\tdemo-dev\tweb\t1\t1\nD\tdemo-dev\tapi\t2\t2\nD\tdemo-dev\tworker\t0\t1\n"
      "S\tdemo-dev\tweb\tClusterIP\t1\nS\tdemo-dev\tapi\tClusterIP\t2\n"
      "R\tdemo-dev\tweb\tAdmitted\tweb.demo.invalid\tweb\tedge\nR\tdemo-dev\tapi\tUnknown\tapi.demo.invalid\tapi\tpassthrough\n"
      "V\tdemo-dev\tworkspace-data\tBound\t10Gi\t10Gi\tdemo-storage\nV\tdemo-dev\tqueue-data\tPending\t5Gi\t-\tdemo-storage\n"
      "C\tdemo-dev\tapp-config\tMutable\t6\nC\tdemo-dev\tfeature-flags\tImmutable\t3\n"
      "E\tdemo-dev\tapp-credentials\tMutable\tOpaque\nE\tdemo-dev\tweb-tls\tImmutable\tkubernetes.io/tls\n"
      "A\tdemo-dev\tP\tListed\nA\tdemo-dev\tD\tListed\nA\tdemo-dev\tS\tListed\nA\tdemo-dev\tR\tListed\nA\tdemo-dev\tV\tListed\nA\tdemo-dev\tC\tListed\nA\tdemo-dev\tE\tListed\n"
      "A\tdemo-pre\tR\tUnavailable\nA\tdemo-pre\tE\tForbidden\n"
      "P\tdemo-pre\tweb-6c8c-q4k7\tRunning\t1\t1\nD\tdemo-pre\tweb\t1\t1\n"
      "P\tdemo-prod\tapi-7f7f-b9r2\tRunning\t2\t2\nD\tdemo-prod\tapi\t2\t2\nS\tdemo-prod\tapi\tClusterIP\t1\n",s,unused);
    s.demo=true;return s;
}
void ClusterBrowser::replace(ClusterSnapshot next){snapshot_=std::move(next);namespace_=selected_=0;kind_=ResourceKind::Pods;}
void ClusterBrowser::move_namespace(int delta){namespace_=next_index(namespace_,snapshot_.namespaces.size(),delta);selected_=0;}
void ClusterBrowser::move_kind(int delta){kind_=static_cast<ResourceKind>(next_index(static_cast<size_t>(kind_),cluster_kind_count,delta));selected_=0;}
void ClusterBrowser::move(int delta){selected_=next_index(selected_,rows().size(),delta);}
std::string ClusterBrowser::current_namespace() const{return namespace_<snapshot_.namespaces.size()?snapshot_.namespaces[namespace_]:std::string{};}
ResourceAccess ClusterBrowser::access() const{
    for(const auto& a:snapshot_.access)if(a.kind==kind_&&a.space==current_namespace())return a.state;
    return ResourceAccess::Unknown;
}
std::vector<const ClusterResource*> ClusterBrowser::rows() const{
    std::vector<const ClusterResource*> out;const auto ns=current_namespace();
    for(const auto& item:snapshot_.items)if(item.kind==kind_&&item.space==ns)out.push_back(&item);
    return out;
}
}
