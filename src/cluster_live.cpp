#include "cluster_live.hpp"
#include "cluster_access.hpp"
#include "json_lite.hpp"
#include <algorithm>
namespace devops {
namespace {
bool alnum(char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9');}
bool name_ok(const std::string& s){
    if(s.empty()||s.size()>253)return false;
    size_t i=0;
    while(i<s.size()){
        size_t end=s.find('.',i);if(end==std::string::npos)end=s.size();
        if(end==i||end-i>63||!alnum(s[i])||!alnum(s[end-1]))return false;
        for(size_t p=i;p<end;++p)if(!alnum(s[p])&&s[p]!='-')return false;
        i=end+1;
    }
    return s.back()!='.';
}
bool cursor_ok(const std::string& s){
    if(s.size()>4096)return false;
    for(unsigned char c:s)if(c<33||c>126)return false;
    return true;
}
std::string encode(const std::string& s){
    const char* hex="0123456789ABCDEF";std::string out;
    for(unsigned char c:s){if(alnum(char(c))||(c>='A'&&c<='Z')||c=='-'||c=='_'||c=='.'||c=='~')out+=char(c);else{out+='%';out+=hex[c>>4];out+=hex[c&15];}}
    return out;
}
bool object_meta(detail::Json& j,const LiveQuery& q,std::string& name){
    std::string space;unsigned seen=0;if(!j.token('{'))return false;
    do{
        std::string k;if(!j.string(k)||!j.token(':'))return false;
        unsigned bit=k=="name"?1:k=="namespace"?2:0;
        if(!bit){if(!j.skip())return false;continue;}
        if(seen&bit)return false;
        seen|=bit;
        if(!j.string(bit==1?name:space,253,true))return false;
    }while(j.token(','));
    if(!j.token('}')||!(seen&1))return false;
    return q.projects?valid_access_namespace(name)&&space.empty():name_ok(name)&&(seen&2)&&space==q.space;
}
bool item(detail::Json& j,const LiveQuery& q,std::string& name){
    if(!j.token('{'))return false;
    unsigned seen=0;
    do{
        std::string k,v;if(!j.string(k)||!j.token(':'))return false;
        unsigned bit=k=="kind"?1:k=="apiVersion"?2:k=="metadata"?4:0;
        if(!bit||seen&bit)return false;
        seen|=bit;
        if(bit==4){if(!object_meta(j,q,name))return false;}
        else if(!j.string(v)||v!=(bit==1?"PartialObjectMetadata":"meta.k8s.io/v1"))return false;
    }while(j.token(','));
    // Some compliant lists omit the per-item type fields; top-level type is checked separately.
    return j.token('}')&&(seen&4);
}
bool list_meta(detail::Json& j,std::string& cursor){
    if(!j.token('{'))return false;
    if(j.token('}'))return true;
    bool seen=false;
    do{
        std::string k;if(!j.string(k)||!j.token(':'))return false;
        if(k=="continue"){if(seen||!j.string(cursor,4096,true)||!cursor_ok(cursor))return false;seen=true;}
        else if(!j.skip())return false;
    }while(j.token(','));
    return j.token('}');
}
}
std::vector<std::string> live_visible_names(const LiveState& s,const std::string& filter){
    if(s.phase!=LivePhase::Ready)return {};
    std::string query=filter;
    for(char& c:query)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
    std::vector<std::string> visible;
    for(const auto& name:s.page.names)if(name.find(query)!=std::string::npos)visible.push_back(name);
    return visible;
}
bool same_live_query(const LiveQuery& a,const LiveQuery& b){return a.projects==b.projects&&a.openshift==b.openshift&&(a.projects||(a.space==b.space&&a.kind==b.kind));}
std::string live_path(const LiveQuery& q,const std::string& continuation){
    if(!cursor_ok(continuation))return {};
    std::string path;
    if(q.projects)path=q.openshift?"/apis/project.openshift.io/v1/projects":"/api/v1/namespaces";
    else{
        if(!valid_access_namespace(q.space)||!*access_resource(q.kind))return {};
        path=q.kind==ResourceKind::Deployments?"/apis/apps/v1":q.kind==ResourceKind::Routes?"/apis/route.openshift.io/v1":"/api/v1";
        path+="/namespaces/"+q.space+"/"+access_resource(q.kind);
    }
    path+="?limit="+std::to_string(live_page_size);
    if(!continuation.empty())path+="&continue="+encode(continuation);
    return path;
}
bool parse_live_page(const LiveQuery& q,const std::string& body,LivePage& out){
    if(body.size()>live_body_limit||live_path(q).empty())return false;
    detail::Json j{body};LivePage p;unsigned seen=0;if(!j.token('{'))return false;
    do{
        std::string k,v;if(!j.string(k)||!j.token(':'))return false;
        unsigned bit=k=="kind"?1:k=="apiVersion"?2:k=="metadata"?4:k=="items"?8:0;
        if(!bit||seen&bit)return false;
        seen|=bit;
        if(bit<4){if(!j.string(v)||v!=(bit==1?"PartialObjectMetadataList":"meta.k8s.io/v1"))return false;}
        else if(bit==4){if(!list_meta(j,p.continuation))return false;}
        else{
            if(!j.token('['))return false;
            if(!j.token(']')){
                do{
                    std::string name;
                    if(p.names.size()>=live_page_size||!item(j,q,name)||std::find(p.names.begin(),p.names.end(),name)!=p.names.end())return false;
                    p.names.push_back(std::move(name));
                }while(j.token(','));
                if(!j.token(']'))return false;
            }
        }
    }while(j.token(','));
    if(!j.token('}'))return false;
    j.ws();
    if(j.p!=body.size()||(seen&11)!=11)return false;
    out=std::move(p);return true;
}
LivePhase live_http_phase(long s){
    if(s==200)return LivePhase::Ready;
    if(s==401)return LivePhase::Unauthorized;
    if(s==403)return LivePhase::Forbidden;
    if(s==404||s==405||s==406)return LivePhase::Unsupported;
    if(s==410)return LivePhase::Expired;
    return LivePhase::Failed;
}
const char* live_message(LivePhase p){
    switch(p){
        case LivePhase::Idle:return "Press A to request this list explicitly.";
        case LivePhase::Loading:return "Requesting metadata over verified HTTPS...";
        case LivePhase::Ready:return "Page received. Names only; not resource health.";
        case LivePhase::Unauthorized:return "Authentication rejected (401). Return and sign in.";
        case LivePhase::Forbidden:return "List forbidden (403) by the server.";
        case LivePhase::Unsupported:return "Metadata endpoint unavailable / unsupported. No full-object fallback.";
        case LivePhase::Expired:return "Continuation expired. Press A to restart.";
        case LivePhase::Failed:return "List failed, cancelled or invalid response.";
    }
    return "Unknown";
}
}
