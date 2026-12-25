#include "cluster_access.hpp"
#include "json_lite.hpp"
namespace devops {
const char* access_resource(ResourceKind k){
    const char* names[]={"pods","deployments","services","routes","persistentvolumeclaims","configmaps","secrets"};
    auto i=static_cast<size_t>(k);return i<cluster_kind_count?names[i]:"";
}
const char* access_verb(AccessVerb v){
    const char* names[]={"list","get","create","update","delete"};
    auto i=static_cast<size_t>(v);return i<5?names[i]:"";
}
const char* access_message(AccessDecision d){
    switch(d){
        case AccessDecision::Idle:return "Choose a namespace and check your permission.";
        case AccessDecision::Checking:return "Waiting for the authorization API...";
        case AccessDecision::Allowed:return "Allowed by the server for this query.";
        case AccessDecision::NotAllowed:return "Not allowed by the server for this query.";
        case AccessDecision::Unauthenticated:return "Authentication rejected (401). Replace token.";
        case AccessDecision::ReviewForbidden:return "Review request forbidden (403); permission unknown.";
        case AccessDecision::Unavailable:return "Authorization API unavailable; permission unknown.";
        case AccessDecision::Failed:return "Review failed or response invalid; permission unknown.";
    }
    return "Permission unknown.";
}
bool valid_access_namespace(const std::string& s){
    if(s.empty()||s.size()>63||s.front()=='-'||s.back()=='-')return false;
    for(char c:s)if(!(c>='a'&&c<='z')&&!(c>='0'&&c<='9')&&c!='-')return false;
    return true;
}
std::string review_payload(const AccessQuery& q){
    if(!valid_access_namespace(q.space)||!*access_resource(q.kind)||!*access_verb(q.verb))return {};
    const char* group=q.kind==ResourceKind::Deployments?"apps":q.kind==ResourceKind::Routes?"route.openshift.io":"";
    return std::string(R"({"apiVersion":"authorization.k8s.io/v1","kind":"SelfSubjectAccessReview","spec":{"resourceAttributes":{"namespace":")")+q.space+"\",\"verb\":\""+access_verb(q.verb)+"\",\"group\":\""+group+"\",\"resource\":\""+access_resource(q.kind)+"\"}}}";
}
namespace {
bool boolean(detail::Json& j,bool& v){
    if(j.literal("true")){v=true;return true;}
    if(j.literal("false")){v=false;return true;}
    return false;
}
bool read_status(detail::Json& j,bool& allowed,bool& uncertain){
    if(!j.token('{'))return false;
    bool seen=false,denied=false,seen_denied=false,seen_error=false,seen_conditional=false;
    do{
        std::string key;if(!j.string(key)||!j.token(':'))return false;
        if(key=="allowed"){if(seen||!boolean(j,allowed))return false;seen=true;}
        else if(key=="denied"){if(seen_denied||!boolean(j,denied))return false;seen_denied=true;}
        else if(key=="evaluationError"){std::string error;if(seen_error||!j.string(error))return false;seen_error=true;uncertain|=!error.empty();}
        else if(key=="conditionalDecision"){if(seen_conditional||!j.skip())return false;seen_conditional=true;uncertain=true;}
        else if(!j.skip())return false;
    }while(j.token(','));
    return j.token('}')&&seen&&!(allowed&&denied);
}
}
AccessDecision parse_review(long status,const std::string& body){
    if(status==401)return AccessDecision::Unauthenticated;
    if(status==403)return AccessDecision::ReviewForbidden;
    if(status==404||status==405||status==429||status>=500)return AccessDecision::Unavailable;
    if((status!=200&&status!=201)||body.size()>32768)return AccessDecision::Failed;
    detail::Json j{body};bool seen=false,kind=false,version=false,allowed=false,uncertain=false;
    if(!j.token('{'))return AccessDecision::Failed;
    do{
        std::string key,v;if(!j.string(key)||!j.token(':'))return AccessDecision::Failed;
        if(key=="kind"){if(kind||!j.string(v)||v!="SelfSubjectAccessReview")return AccessDecision::Failed;kind=true;}
        else if(key=="apiVersion"){if(version||!j.string(v)||v!="authorization.k8s.io/v1")return AccessDecision::Failed;version=true;}
        else if(key=="status"){if(seen||!read_status(j,allowed,uncertain))return AccessDecision::Failed;seen=true;}
        else if(!j.skip())return AccessDecision::Failed;
    }while(j.token(','));
    if(!j.token('}'))return AccessDecision::Failed;
    j.ws();
    if(j.p!=body.size()||!seen||!kind||!version||uncertain)return AccessDecision::Failed;
    return allowed?AccessDecision::Allowed:AccessDecision::NotAllowed;
}
}
