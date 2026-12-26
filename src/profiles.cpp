#include "profiles.hpp"
#include "cloud_connection.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cctype>
#include <utility>
namespace devops {
const std::vector<std::string> services{"SSH","AWS","Azure","OpenShift","Kubernetes","GitHub","GitHub Actions","Chromium NX2"};
const std::vector<Environment>& default_environments(){
    static const std::vector<Environment> items{{"dev","Certification/Development",0x79c6ff,false},{"pre","Preproduction",0xffc477,false},{"prod","Production",0xff9a9d,true}};
    return items;
}
const std::vector<unsigned>& environment_colors(){
    static const std::vector<unsigned> colors{0x79c6ff,0xffc477,0xff9a9d,0x58e6b0,0xb2a5ff,0x62d7e9};
    return colors;
}
std::string legacy_environment(const std::string& value){
    if(value=="Lab"||value=="Development"||value=="Test")return "dev";
    if(value=="Staging")return "pre";
    if(value=="Production")return "prod";
    return {};
}
unsigned default_port(const std::string& service){return service=="SSH"?22:443;}
bool valid_environment_name(const std::string& name){
    if(name.empty()||name.size()>48||name.front()==' '||name.back()==' ')return false;
    // Latin-1 printable UTF-8 plus ASCII, excluding control and invisible soft hyphen.
    for(size_t i=0;i<name.size();++i){
        unsigned char c=name[i];
        if(c>=32&&c<=126)continue;
        if(c==0xc3&&i+1<name.size()&&(unsigned char)name[i+1]>=0x80&&(unsigned char)name[i+1]<=0xbf){++i;continue;}
        return false;
    }
    return true;
}
bool valid_host(const std::string& host){
    if(host.empty())return true;
    if(host.size()>253||host.front()=='.'||host.back()=='.')return false;
    size_t len=0;unsigned char prev=0;
    for(unsigned char c:host){
        if(c=='.'){if(!len||prev=='-')return false;len=0;}
        else {
            if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-')||(!len&&c=='-')||++len>63)return false;
        }
        prev=c;
    }
    return len&&prev!='-';
}
std::vector<size_t> ProfileBrowser::visible(const ProfileStore& store) const {
    std::vector<size_t> out;
    for(size_t i=0;i<store.items().size();++i)
        if((filter_==0 || store.items()[i].service==services[filter_-1]) && (environment_.empty()||store.items()[i].environment==environment_)) out.push_back(i);
    return out;
}
std::optional<size_t> ProfileBrowser::selected(const ProfileStore& store) const {
    const auto list=visible(store);
    if(cursor_>=list.size()) return std::nullopt;
    return list[cursor_];
}
void ProfileBrowser::set_filter(size_t value) {
    if(value>services.size() || value==filter_) return;
    filter_=value; cursor_=0;
}
void ProfileBrowser::cycle_filter(int delta) {
    const int n=int(services.size()+1);
    set_filter(size_t((int(filter_)+(delta<0?-1:1)+n)%n));
}
void ProfileBrowser::move(const ProfileStore& store,int delta) {
    const auto count=visible(store).size();
    if(count==0) { cursor_=0; return; }
    cursor_=std::min(cursor_,count-1);
    cursor_=(cursor_+count+(delta<0?count-1:1))%count;
}
void ProfileBrowser::clamp(const ProfileStore& store) {
    if(!environment_.empty()&&!store.environment(environment_))environment_.clear();
    const auto count=visible(store).size();
    cursor_=count?std::min(cursor_,count-1):0;
}
void ProfileBrowser::select_row(const ProfileStore& store,size_t position) {
    if(position<visible(store).size()) cursor_=position;
}
void ProfileBrowser::select_index(const ProfileStore& store,size_t index) {
    if(index>=store.items().size()) { clamp(store); return; }
    auto list=visible(store);
    auto it=std::find(list.begin(),list.end(),index);
    if(it==list.end()) { set_filter(0); set_environment(store,""); list=visible(store); it=std::find(list.begin(),list.end(),index); }
    if(it!=list.end()) cursor_=size_t(it-list.begin());
}
void ProfileBrowser::set_environment(const ProfileStore& store,const std::string& id) {
    if((!id.empty()&&!store.environment(id))||id==environment_)return;
    environment_=id;cursor_=0;
}
void ProfileBrowser::cycle_environment(const ProfileStore& store,int delta) {
    const auto& env=store.environments();size_t pos=0;
    for(size_t i=0;i<env.size();++i)if(env[i].id==environment_)pos=i+1;
    const size_t count=env.size()+1;
    pos=(pos+count+(delta<0?count-1:1))%count;
    set_environment(store,pos?env[pos-1].id:"");
}
bool valid_profile(const Profile& p, std::string& error) {
    if(p.name.empty()||p.name.size()>32||p.name.front()==' '||p.name.back()==' '||
       !std::all_of(p.name.begin(),p.name.end(),[](unsigned char ch){return (ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='-'||ch=='_'||ch==' ';})){
        error="Name: 1-32 letters, digits, spaces, - or _.";return false;
    }
    if(std::find(services.begin(),services.end(),p.service)==services.end()||p.environment.empty()){
        error="Unsupported service or environment.";return false;
    }
    if(!valid_host(p.host)||p.port>65535){error="Host only (DNS or IPv4), port 1-65535 or default.";return false;}
    if((!p.cloud_region.empty()&&(p.service!="AWS"||!valid_cloud_region(p.cloud_region)))||
       (!p.cloud_tenant.empty()&&(p.service!="Azure"||!valid_cloud_guid(p.cloud_tenant)))||
       (!p.cloud_client.empty()&&(p.service!="Azure"||!valid_cloud_guid(p.cloud_client)))){
        error="Invalid or mismatched cloud configuration.";return false;
    }
    error.clear();return true;
}
const Environment* ProfileStore::environment(const std::string& id)const{
    for(const auto& e:environments_)if(e.id==id)return &e;
    return nullptr;
}
std::string ProfileStore::environment_name(const std::string& id)const{
    auto e=environment(id);return e?e->name:"Unknown environment";
}
size_t ProfileStore::count_environment(const std::string& id)const{
    return std::count_if(items_.begin(),items_.end(),[&](const Profile& p){return p.environment==id;});
}
bool ProfileStore::add_environment(const std::string& name,std::string& error){
    if(!writable_||environments_.size()>=environment_limit){error="Environment file read-only or limit reached.";return false;}
    if(!valid_environment_name(name)||std::any_of(environments_.begin(),environments_.end(),[&](const Environment& e){return e.name==name;})){error="Invalid or duplicate environment name.";return false;}
    size_t n=1;while(environment("custom-"+std::to_string(n)))++n;
    environments_.push_back({"custom-"+std::to_string(n),name,0x58e6b0,false});error.clear();return true;
}
bool ProfileStore::update_environment(size_t index,const std::string& name,unsigned color,bool critical,std::string& error){
    if(!writable_||index>=environments_.size()||!valid_environment_name(name)||std::find(environment_colors().begin(),environment_colors().end(),color)==environment_colors().end()){error="Invalid environment or read-only file.";return false;}
    for(size_t i=0;i<environments_.size();++i)if(i!=index&&environments_[i].name==name){error="Environment name already exists.";return false;}
    auto& e=environments_[index];e.name=name;e.color=color;e.critical=critical||e.id=="prod";error.clear();return true;
}
bool ProfileStore::erase_environment(size_t index,std::string& error){
    if(!writable_||index<3||index>=environments_.size()){error="Built-in categories cannot be deleted.";return false;}
    if(count_environment(environments_[index].id)){error="Move profiles to another category first.";return false;}
    environments_.erase(environments_.begin()+index);error.clear();return true;
}
bool ProfileStore::upsert(size_t i,const Profile& p,std::string& error){
    if(!writable_){error="Profile file is read-only.";return false;}
    if(!valid_profile(p,error))return false;
    if(!environment(p.environment)){error="Unknown environment.";return false;}
    if(i>items_.size()||(i==items_.size()&&i>=limit)){error="Invalid index or profile limit reached.";return false;}
    for(size_t n=0;n<items_.size();++n)if(n!=i&&items_[n].name==p.name){error="Profile name already exists.";return false;}
    if(i==items_.size())items_.push_back(p);else items_[i]=p;error.clear();return true;
}
bool ProfileStore::erase(size_t i){if(!writable_||i>=items_.size())return false;items_.erase(items_.begin()+i);return true;}
namespace {
std::vector<std::string> split(const std::string& s){
    std::vector<std::string> parts;size_t start=0;
    while(true){auto end=s.find('\t',start);parts.push_back(s.substr(start,end-start));if(end==std::string::npos)break;start=end+1;}return parts;
}
bool number(const std::string& s,unsigned& value,unsigned max){
    if(s.empty()||s.size()>8)return false;
    value=0;
    for(unsigned char c:s){if(c<'0'||c>'9'||value>(max-(c-'0'))/10)return false;value=value*10+c-'0';}return value<=max;
}
bool valid_id(const std::string& id){
    if(id=="dev"||id=="pre"||id=="prod")return true;
    unsigned n=0;return id.rfind("custom-",0)==0&&number(id.substr(7),n,1000000)&&n>0;
}
}
bool ProfileStore::load(const std::string& path,std::string& error){
    items_.clear();environments_=default_environments();writable_=true;error.clear();
    FILE* f=std::fopen(path.c_str(),"rb");
    if(!f){if(errno==ENOENT)return true;writable_=false;error="Unable to open profile file.";return false;}
    char header[64];bool ok=std::fgets(header,sizeof(header),f)!=nullptr;
    bool old=ok&&std::string(header)=="DEVOPSNX2-PROFILES-1\n";
    const bool v3=ok&&std::string(header)=="DEVOPSNX2-PROFILES-3\n";
    ok=ok&&(old||v3||std::string(header)=="DEVOPSNX2-PROFILES-2\n");
    ProfileStore parsed;if(!old)parsed.environments_.clear();
    while(ok){
        std::string row;int c=0;
        while((c=std::fgetc(f))!=EOF&&c!='\n'){if(c==0||row.size()>=512){ok=false;break;}row.push_back(char(c));}
        if(!ok)break;
        if(c==EOF){if(!row.empty()||std::ferror(f))ok=false;break;}
        auto a=split(row);
        if(old){
            if(a.size()!=3||legacy_environment(a[2]).empty()){ok=false;break;}
            ok=parsed.upsert(parsed.items_.size(),{a[0],a[1],legacy_environment(a[2])},error);
        }else if(a.size()==5&&a[0]=="E"){
            unsigned color=0,critical=0;
            const size_t n=parsed.environments_.size();const auto& defaults=default_environments();
            if(n>=environment_limit||!valid_id(a[1])||!valid_environment_name(a[2])||!number(a[3],color,0xffffff)||!number(a[4],critical,1)||
               std::find(environment_colors().begin(),environment_colors().end(),color)==environment_colors().end()||
               (n<3&&a[1]!=defaults[n].id)||(n>=3&&a[1].rfind("custom-",0)!=0)||
               (a[1]=="prod"&&!critical)||parsed.environment(a[1])||std::any_of(parsed.environments_.begin(),parsed.environments_.end(),[&](const Environment& e){return e.name==a[2];})||!parsed.items_.empty()){ok=false;break;}
            parsed.environments_.push_back({a[1],a[2],color,critical!=0});
        }else if(a[0]=="P"&&a.size()==(v3?9u:6u)){
            unsigned port=0;ok=number(a[5],port,65535);
            if(ok){Profile p{a[1],a[2],a[3],a[4],port};if(v3){p.cloud_region=a[6];p.cloud_tenant=a[7];p.cloud_client=a[8];}ok=parsed.upsert(parsed.items_.size(),p,error);}
        }else ok=false;
    }
    std::fclose(f);
    if(!ok||parsed.environments_.size()<3){writable_=false;error="Invalid profile file; original preserved. No profiles loaded.";return false;}
    *this=std::move(parsed);error=!v3?"Legacy profiles migrated in memory; save to upgrade.":"";return true;
}
bool ProfileStore::save(const std::string& path,std::string& error)const{
    if(!writable_){error="Profile file is read-only.";return false;}
    const auto temp=path+".tmp";FILE* f=std::fopen(temp.c_str(),"wb");
    if(!f){error="Unable to write profile file.";return false;}
    bool ok=std::fputs("DEVOPSNX2-PROFILES-3\n",f)>=0;
    for(const auto& e:environments_)if(std::fprintf(f,"E\t%s\t%s\t%u\t%u\n",e.id.c_str(),e.name.c_str(),e.color,unsigned(e.critical))<0)ok=false;
    for(const auto& p:items_)if(std::fprintf(f,"P\t%s\t%s\t%s\t%s\t%u\t%s\t%s\t%s\n",p.name.c_str(),p.service.c_str(),p.environment.c_str(),p.host.c_str(),p.port,p.cloud_region.c_str(),p.cloud_tenant.c_str(),p.cloud_client.c_str())<0)ok=false;
    if(std::fflush(f)!=0)ok=false;
    if(std::fclose(f)!=0)ok=false;
    if(!ok||std::rename(temp.c_str(),path.c_str())!=0){std::remove(temp.c_str());error="Profile save failed; existing file preserved.";return false;}
    error.clear();return true;
}
}
