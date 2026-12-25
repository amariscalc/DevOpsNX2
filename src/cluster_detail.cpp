#include "cluster_detail.hpp"
#include "json_lite.hpp"
#include <algorithm>
namespace devops {
namespace {
bool name_ok(const std::string& name){
    if(name.empty()||name.size()>253)return false;
    auto alnum=[](char c){return (c>='a'&&c<='z')||(c>='0'&&c<='9');};
    size_t i=0;
    while(i<name.size()){
        size_t e=name.find('.',i);if(e==std::string::npos)e=name.size();
        if(e==i||e-i>63||!alnum(name[i])||!alnum(name[e-1]))return false;
        for(size_t p=i;p<e;++p)if(!alnum(name[p])&&name[p]!='-')return false;
        i=e+1;
    }
    return name.back()!='.';
}
bool common(const std::string& c){return c=="Name"||c=="Age"||c=="Created At";}
bool allowed(ResourceKind k,const std::string& c){
    if(common(c))return true;
    switch(k){
        case ResourceKind::Pods:return c=="Ready"||c=="Status"||c=="Restarts";
        case ResourceKind::Deployments:return c=="Ready"||c=="Up-to-date"||c=="Available";
        case ResourceKind::Services:return c=="Type"||c=="Cluster-IP"||c=="External-IP"||c=="Port(s)"||c=="Ports";
        case ResourceKind::Routes:return c=="Host/Port"||c=="Host"||c=="Service"||c=="Port"||c=="Termination"||c=="Wildcard";
        case ResourceKind::PVCs:return c=="Status"||c=="Volume"||c=="Capacity"||c=="Access Modes"||c=="StorageClass"||c=="Storage Class"||c=="VolumeAttributesClass";
        case ResourceKind::ConfigMaps:return c=="Data";
        case ResourceKind::Secrets:return c=="Type"||c=="Data";
    }
    return false;
}
bool text_ok(const std::string& s){
    for(unsigned char c:s)if(c<32||c>126)return false;
    return s.size()<=253;
}
bool column(detail::Json& j,std::string& name){
    if(!j.token('{'))return false;
    bool seen=false;
    do{
        std::string k;if(!j.string(k)||!j.token(':'))return false;
        if(k=="name"){if(seen||!j.string(name,64,true)||name.empty()||!text_ok(name))return false;seen=true;}
        else if(!j.skip())return false;
    }while(j.token(','));
    return j.token('}')&&seen;
}
struct Cell {std::string value;bool numeric=false;};
bool scalar(detail::Json& j,Cell& c){
    j.ws();if(j.p<j.s.size()&&j.s[j.p]=='"')return j.string(c.value,253,true)&&text_ok(c.value);
    if(j.literal("null")){c.value="-";return true;}
    if(j.literal("true")){c.value="true";return true;}
    if(j.literal("false")){c.value="false";return true;}
    c.numeric=j.number(c.value);return c.numeric&&c.value.size()<=64;
}
bool row(detail::Json& j,std::vector<Cell>& cells){
    if(!j.token('{'))return false;
    bool seen=false,object_seen=false;
    do{
        std::string k;if(!j.string(k)||!j.token(':'))return false;
        if(k=="cells"){
            if(seen||!j.token('['))return false;
            seen=true;
            if(!j.token(']')){
                do{Cell c;if(cells.size()>=32||!scalar(j,c))return false;cells.push_back(std::move(c));}while(j.token(','));
                if(!j.token(']'))return false;
            }
        }else if(k=="object"){
            if(object_seen)return false;
            object_seen=true;
            if(!j.literal("null")&&!(j.token('{')&&j.token('}')))return false;
        }else if(k=="conditions"){if(!j.skip())return false;}
        else return false;
    }while(j.token(','));
    return j.token('}')&&seen;
}
}
std::string detail_path(const LiveQuery& q,const std::string& name){
    if(q.projects||!name_ok(name))return {};
    auto path=live_path(q);
    auto pos=path.find('?');
    if(path.empty()||pos==std::string::npos)return {};
    return path.substr(0,pos)+"/"+name+"?includeObject=None";
}
bool parse_resource_table(const LiveQuery& q,const std::string& name,const std::string& body,std::vector<DetailField>& out){
    if(detail_path(q,name).empty()||body.size()>live_body_limit)return false;
    detail::Json j{body};std::vector<std::string> columns;std::vector<Cell> cells;
    unsigned seen=0;if(!j.token('{'))return false;
    do{
        std::string k,v;if(!j.string(k)||!j.token(':'))return false;
        unsigned bit=k=="kind"?1:k=="apiVersion"?2:k=="columnDefinitions"?4:k=="rows"?8:k=="metadata"?16:0;
        if(!bit||(seen&bit))return false;
        seen|=bit;
        if(bit<4){if(!j.string(v)||v!=(bit==1?"Table":"meta.k8s.io/v1"))return false;}
        else if(bit==4){
            if(!j.token('['))return false;
            if(!j.token(']')){
                do{std::string c;if(columns.size()>=32||!column(j,c)||std::find(columns.begin(),columns.end(),c)!=columns.end())return false;columns.push_back(std::move(c));}while(j.token(','));
                if(!j.token(']'))return false;
            }
        }else if(bit==8){
            if(!j.token('[')||!row(j,cells)||!j.token(']'))return false;
        }else if(!j.skip())return false;
    }while(j.token(','));
    if(!j.token('}'))return false;
    j.ws();
    if(j.p!=body.size()||(seen&15)!=15||columns.size()!=cells.size())return false;
    std::vector<DetailField> result;bool matched=false;
    for(size_t i=0;i<columns.size();++i){
        const auto& c=columns[i];const auto& v=cells[i];
        if(c=="Name"){if(v.numeric||v.value!=name)return false;matched=true;}
        if(!allowed(q.kind,c))continue;
        if(c=="Data"&&(!v.numeric||v.value.empty()||v.value.find_first_not_of("0123456789")!=std::string::npos))return false;
        result.push_back({c,v.value});
    }
    if(!matched)return false;
    out=std::move(result);return true;
}
}
