#include "profiles.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
namespace devops {
const std::vector<std::string> services{"SSH","AWS","Azure","OpenShift","Kubernetes"};
const std::vector<std::string> environments{"Lab","Development","Test","Staging","Production"};
std::vector<size_t> ProfileBrowser::visible(const ProfileStore& store) const {
    std::vector<size_t> out;
    for(size_t i=0;i<store.items().size();++i)
        if(filter_==0 || store.items()[i].service==services[filter_-1]) out.push_back(i);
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
    if(it==list.end()) { set_filter(0); list=visible(store); it=std::find(list.begin(),list.end(),index); }
    if(it!=list.end()) cursor_=size_t(it-list.begin());
}
bool valid_profile(const Profile& p, std::string& error) {
    if(p.name.empty() || p.name.size()>32 || p.name.front()==' ' || p.name.back()==' ' ||
        !std::all_of(p.name.begin(),p.name.end(),[](unsigned char ch){
            return (ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='-'||ch=='_'||ch==' ';
        })) { error="Name: 1-32 letters, digits, spaces, - or _."; return false; }
    if(std::find(services.begin(),services.end(),p.service)==services.end() ||
       std::find(environments.begin(),environments.end(),p.environment)==environments.end()) {
        error="Unsupported service or environment."; return false;
    }
    error.clear(); return true;
}
bool ProfileStore::upsert(size_t i,const Profile& p,std::string& error) {
    if(!writable_) { error="Profile file is read-only after a load error."; return false; }
    if(!valid_profile(p,error)) return false;
    if(i>items_.size() || (i==items_.size()&&i>=limit)) { error="Invalid index or profile limit reached."; return false; }
    for(size_t n=0;n<items_.size();++n) if(n!=i && items_[n].name==p.name) { error="Profile name already exists."; return false; }
    if(i==items_.size()) items_.push_back(p); else items_[i]=p;
    error.clear(); return true;
}
bool ProfileStore::erase(size_t i) {
    if(!writable_ || i>=items_.size()) return false;
    items_.erase(items_.begin()+i); return true;
}
bool ProfileStore::load(const std::string& path,std::string& error) {
    items_.clear(); writable_=true; error.clear();
    FILE* f=std::fopen(path.c_str(),"rb");
    if(!f) { if(errno==ENOENT) return true; writable_=false; error="Unable to open profile file."; return false; }
    char buf[128]; std::vector<Profile> parsed;
    bool ok=std::fgets(buf,sizeof(buf),f) && std::string(buf)=="DEVOPSNX2-PROFILES-1\n";
    // Read bounded rows, reject malformed, excessive or embedded-NUL records.
    while(ok) {
        std::string row; int c=0;
        while((c=std::fgetc(f))!=EOF && c!='\n') {
            if(c==0 || row.size()>=116) { ok=false; break; }
            row.push_back(char(c));
        }
        if(!ok) break;
        if(c==EOF) { if(!row.empty() || std::ferror(f)) ok=false; break; }
        auto a=row.find('\t'),b=a==std::string::npos?a:row.find('\t',a+1);
        if(a==std::string::npos || b==std::string::npos || row.find('\t',b+1)!=std::string::npos || parsed.size()>=limit) { ok=false; break; }
        Profile p{row.substr(0,a),row.substr(a+1,b-a-1),row.substr(b+1)};
        if(!valid_profile(p,error) || std::any_of(parsed.begin(),parsed.end(),[&](const Profile& v){return v.name==p.name;})) { ok=false; break; }
        parsed.push_back(p);
    }
    std::fclose(f);
    if(!ok) { writable_=false; error="Invalid profile file; original preserved. No profiles loaded."; return false; }
    items_=std::move(parsed); return true;
}
bool ProfileStore::save(const std::string& path,std::string& error) const {
    if(!writable_) { error="Profile file is read-only."; return false; }
    const auto temp=path+".tmp";
    FILE* f=std::fopen(temp.c_str(),"wb");
    if(!f) { error="Unable to write profile file."; return false; }
    bool ok=std::fputs("DEVOPSNX2-PROFILES-1\n",f)>=0;
    for(const auto& p:items_) if(std::fprintf(f,"%s\t%s\t%s\n",p.name.c_str(),p.service.c_str(),p.environment.c_str())<0) ok=false;
    if(std::fflush(f)!=0) ok=false;
    if(std::fclose(f)!=0) ok=false;
    if(!ok || std::rename(temp.c_str(),path.c_str())!=0) {
        std::remove(temp.c_str()); error="Profile save failed; existing file preserved."; return false;
    }
    error.clear(); return true;
}
}
