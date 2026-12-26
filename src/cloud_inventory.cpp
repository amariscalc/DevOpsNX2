#include "cloud_inventory.hpp"
#include <algorithm>
#include <iterator>
#include <fstream>
#include <sstream>
#include <utility>
namespace devops {
const char* cloud_provider_name(CloudProvider p){return p==CloudProvider::AWS?"AWS":"Azure";}
std::vector<std::string> cloud_kinds(CloudProvider p){
    return p==CloudProvider::AWS?std::vector<std::string>{"All","EC2","EKS","RDS","S3","Lambda"}:std::vector<std::string>{"All","VM","AKS","Storage","AppService","SQL"};
}
namespace {
std::vector<std::string> split(const std::string& line){
    std::vector<std::string> f;size_t p=0;
    for(;;){auto n=line.find('\t',p);f.push_back(line.substr(p,n==std::string::npos?n:n-p));if(n==std::string::npos)return f;p=n+1;}
}
bool label(const std::string& s,size_t limit){
    if(s.empty()||s.size()>limit)return false;
    for(unsigned char c:s)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'))return false;
    return true;
}
constexpr const char* states[]={"All","Failed","Pending","Stopped","Running","Available","Unknown"};
bool state_ok(const std::string& s){
    return std::find(std::begin(states)+1,std::end(states),s)!=std::end(states);
}
std::string fold(std::string s){
    for(char& c:s)if(c>='A'&&c<='Z')c+='a'-'A';
    return s;
}
size_t cycle(size_t i,size_t count,int delta){return count?(i+count+(delta<0?count-1:1))%count:0;}
}
bool parse_cloud_inventory(const std::string& data,CloudProvider p,const std::string& profile,CloudSnapshot& out,std::string& notice){
    auto reject=[&](const char* s){notice=s;return false;};
    if(data.empty()||data.size()>cloud_snapshot_limit)return reject("Missing inventory or exceeds 64 KiB.");
    if(profile.empty()||profile.size()>128||profile.find_first_of("\t\r\n")!=std::string::npos)return reject("Activate a matching cloud profile.");
    std::istringstream input(data);std::string line;
    auto read=[&](){if(!std::getline(input,line))return false;if(!line.empty()&&line.back()=='\r')line.pop_back();return true;};
    if(!read()||line!="DEVOPSNX2_CLOUD_V1\t"+std::string(cloud_provider_name(p))+"\t"+profile)return reject("Inventory does not match the active provider/profile.");
    CloudSnapshot next;next.provider=p;next.profile=profile;const auto kinds=cloud_kinds(p);
    while(read()){
        if(line.empty()||line.size()>256||next.items.size()>=cloud_row_limit)return reject("Invalid row or inventory limit.");
        auto f=split(line);
        if(f.size()!=4||std::find(kinds.begin()+1,kinds.end(),f[0])==kinds.end()||!label(f[1],96)||!label(f[2],48)||!state_ok(f[3]))return reject("Invalid inventory field.");
        for(const auto& item:next.items)if(item.kind==f[0]&&item.name==f[1]&&item.location==f[2])return reject("Duplicate inventory row.");
        next.items.push_back({f[0],f[1],f[2],f[3]});
    }
    out=std::move(next);notice="Local inventory loaded / not live.";return true;
}
bool load_cloud_inventory(const std::string& path,CloudProvider p,const std::string& profile,CloudSnapshot& out,std::string& notice){
    std::ifstream f(path,std::ios::binary);
    if(!f){notice="Inventory file not found.";return false;}
    std::string data;char buf[4096];
    while(f.read(buf,sizeof(buf))||f.gcount()){
        if(data.size()+size_t(f.gcount())>cloud_snapshot_limit){notice="Inventory exceeds 64 KiB.";return false;}
        data.append(buf,size_t(f.gcount()));
    }
    if(!f.eof()||f.bad()){notice="Inventory could not be read.";return false;}
    return parse_cloud_inventory(data,p,profile,out,notice);
}
CloudSnapshot demo_cloud(CloudProvider p){
    CloudSnapshot s;std::string notice;
    const auto rows=p==CloudProvider::AWS?
      "EC2\tdemo-api\teu-west-1\tRunning\nEC2\tdemo-batch\teu-west-1\tStopped\nEKS\tdemo-cluster\teu-west-1\tAvailable\nRDS\tdemo-db\teu-west-1\tAvailable\nS3\tdemo-assets\teu-west-1\tUnknown\nLambda\tdemo-worker\teu-west-1\tPending\n":
      "VM\tdemo-api\twesteurope\tRunning\nVM\tdemo-batch\twesteurope\tStopped\nAKS\tdemo-cluster\twesteurope\tAvailable\nStorage\tdemoassets\twesteurope\tUnknown\nAppService\tdemo-web\twesteurope\tRunning\nSQL\tdemo-db\twesteurope\tFailed\n";
    parse_cloud_inventory("DEVOPSNX2_CLOUD_V1\t"+std::string(cloud_provider_name(p))+"\tDemo\n"+rows,p,"Demo",s,notice);
    s.demo=true;return s;
}
void CloudBrowser::replace(CloudSnapshot s){data_=std::move(s);reset_filters();}
void CloudBrowser::reset_filters(){close_detail();query_.clear();kind_=state_=selected_=0;}
bool CloudBrowser::search(const std::string& value){
    if(!value.empty()&&!label(value,96))return false;
    close_detail();
    query_=value;
    selected_=0;
    return true;
}
const char* CloudBrowser::state() const{return states[state_];}
void CloudBrowser::next_state(){close_detail();state_=cycle(state_,std::size(states),1);selected_=0;}
void CloudBrowser::move_kind(int delta){close_detail();kind_=cycle(kind_,cloud_kinds(data_.provider).size(),delta);selected_=0;}
bool CloudBrowser::inspect(){
    inspecting_=selected_<rows().size();
    return inspecting_;
}
void CloudBrowser::move_page(int delta){
    const auto count=rows().size();
    if(!count||!delta)return;
    const auto start=selected_/page_size*page_size;
    if(delta<0)selected_=start>=page_size?start-page_size:0;
    else if(start+page_size<count)selected_=start+page_size;
}
void CloudBrowser::move(int delta){selected_=cycle(selected_,rows().size(),delta);}
std::vector<const CloudResource*> CloudBrowser::rows() const{
    auto kinds=cloud_kinds(data_.provider);std::vector<const CloudResource*> out;
    const auto term=fold(query_);
    for(const auto& item:data_.items){
        if(kind_ && item.kind!=kinds[kind_])continue;
        if(state_ && item.state!=state())continue;
        if(!term.empty() && fold(item.name).find(term)==std::string::npos &&
           fold(item.location).find(term)==std::string::npos)continue;
        out.push_back(&item);
    }
    return out;
}
}
