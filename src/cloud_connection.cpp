#include "cloud_connection.hpp"
#include "json_lite.hpp"
#include <algorithm>
#include <iterator>
#include <string_view>
namespace devops {
bool valid_cloud_region(const std::string& value){
    // Public AWS partition, selected IAM Identity Center regions.
    constexpr std::string_view regions[]={"us-east-1","us-east-2","us-west-1","us-west-2","af-south-1","ap-east-1","ap-south-1","ap-south-2","ap-northeast-1","ap-northeast-2","ap-northeast-3","ap-southeast-1","ap-southeast-2","ap-southeast-3","ca-central-1","eu-central-1","eu-central-2","eu-west-1","eu-west-2","eu-west-3","eu-north-1","eu-south-1","eu-south-2","me-south-1","me-central-1","sa-east-1"};
    return std::find(std::begin(regions),std::end(regions),value)!=std::end(regions);
}
bool valid_cloud_guid(const std::string& s){
    if(s.size()!=36)return false;
    bool nonzero=false;
    for(size_t i=0;i<s.size();++i){
        if(i==8||i==13||i==18||i==23){if(s[i]!='-')return false;}
        else{const char c=s[i];if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return false;if(c!='0')nonzero=true;}
    }
    return nonzero;
}
std::string cloud_endpoint(const CloudConnection& c,CloudEndpoint e){
    if(c.profile.empty())return {};
    if(e!=CloudEndpoint::Identity&&e!=CloudEndpoint::ControlPlane)return {};
    if(c.provider==CloudProvider::Azure)
        return e==CloudEndpoint::Identity?"https://login.microsoftonline.com/":"https://management.azure.com/";
    if(c.provider!=CloudProvider::AWS||!valid_cloud_region(c.region))return {};
    return "https://"+std::string(e==CloudEndpoint::Identity?"oidc.":"sts.")+c.region+".amazonaws.com/";
}
bool cloud_config_ready(const CloudConnection& c){
    if(c.profile.empty())return false;
    if(c.provider==CloudProvider::AWS)return valid_cloud_region(c.region);
    if(c.provider==CloudProvider::Azure)return valid_cloud_guid(c.tenant)&&valid_cloud_guid(c.client);
    return false;
}
AzureDeviceEndpoints azure_device_endpoints(const CloudConnection& cfg){
    if(cfg.provider!=CloudProvider::Azure||!cloud_config_ready(cfg))return {};
    const std::string base="https://login.microsoftonline.com/"+cfg.tenant+"/oauth2/v2.0/";
    return {base+"devicecode",base+"token"};
}
bool azure_verification_uri(const std::string& uri){
    // Accept only Microsoft's documented public-cloud device sign-in page.
    return uri=="https://microsoft.com/devicelogin"||uri=="https://www.microsoft.com/devicelogin";
}
bool valid_azure_group(const std::string& value){
    if(value.empty()||value.size()>90||value=="."||value==".."||value.back()=='.')return false;
    for(char c:value)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='('||c==')'))return false;
    return true;
}
std::string azure_group_url(const std::string& subscription,const std::string& group){
    if(!valid_cloud_guid(subscription)||!valid_azure_group(group))return {};
    std::string encoded;
    for(char c:group)encoded+=c=='('?"%28":c==')'?"%29":std::string(1,c);
    return "https://management.azure.com/subscriptions/"+subscription+"/resourceGroups/"+encoded+"/resources?api-version=2021-04-01&$top=50";
}
unsigned azure_token_lifetime(const std::string& body){
    if(body.size()>32768)return 0;
    detail::Json j{body};if(!j.token('{'))return 0;
    unsigned seconds=0;bool seen=false;
    do{
        std::string key,v;if(!j.string(key)||!j.token(':'))return 0;
        if(key=="expires_in"){
            if(seen||!j.number(v)||v.empty()||v.size()>5||v.find_first_not_of("0123456789")!=std::string::npos)return 0;
            seen=true;seconds=static_cast<unsigned>(std::stoul(v));
        }else if(!j.skip())return 0;
    }while(j.token(','));
    if(!j.token('}'))return 0;
    j.ws();if(j.p!=body.size()||seconds<=5||seconds>86400)return 0;
    return std::min(seconds-5,600u);
}
bool parse_azure_resource_page(const std::string& body,AzureReadView& out){
    if(body.size()>128*1024)return false;
    detail::Json j{body};AzureReadView next;bool value=false,link=false;
    if(!j.token('{'))return false;
    do{
        std::string key;if(!j.string(key)||!j.token(':'))return false;
        if(key=="value"){
            if(value||!j.token('['))return false;
            value=true;
            if(!j.token(']')){
                do{
                    if(next.rows.size()>=50||!j.token('{'))return false;
                    AzureResourceRow row;unsigned seen=0;
                    do{
                        std::string k;if(!j.string(k)||!j.token(':'))return false;
                        unsigned bit=k=="name"?1:k=="type"?2:k=="location"?4:0;
                        if(bit){
                            if(seen&bit)return false;
                            seen|=bit;
                            auto& field=bit==1?row.name:bit==2?row.type:row.location;
                            if(!j.string(field,160,true))return false;
                            for(char& c:field)if(static_cast<unsigned char>(c)<32||static_cast<unsigned char>(c)>126)c='?';
                        }else if(!j.skip())return false;
                    }while(j.token(','));
                    if(!j.token('}')||seen!=7||row.name.empty()||row.type.empty()||row.location.empty())return false;
                    next.rows.push_back(std::move(row));
                }while(j.token(','));
                if(!j.token(']'))return false;
            }
        }else if(key=="nextLink"){
            if(link)return false;
            link=true;std::string ignored;
            if(j.literal("null")){}else if(j.string(ignored,4096,true))next.partial=!ignored.empty();else return false;
        }else if(!j.skip())return false;
    }while(j.token(','));
    if(!j.token('}'))return false;
    j.ws();if(j.p!=body.size()||!value)return false;
    next.notice=next.partial?"First page only / more resources may exist.":"Authorized resource metadata received.";
    out=std::move(next);return true;
}
const char* cloud_endpoint_label(CloudProvider p,CloudEndpoint e){
    return p==CloudProvider::AWS?(e==CloudEndpoint::Identity?"IAM Identity Center OIDC":"Regional STS"):(e==CloudEndpoint::Identity?"Microsoft Entra ID":"Azure Resource Manager");
}
}
