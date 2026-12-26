#include "cloud_connection.hpp"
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
const char* cloud_endpoint_label(CloudProvider p,CloudEndpoint e){
    return p==CloudProvider::AWS?(e==CloudEndpoint::Identity?"IAM Identity Center OIDC":"Regional STS"):(e==CloudEndpoint::Identity?"Microsoft Entra ID":"Azure Resource Manager");
}
}
