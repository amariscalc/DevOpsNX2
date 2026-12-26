#pragma once
#include "cloud_inventory.hpp"
#include "diagnostic_state.hpp"
#include <array>
namespace devops {
enum class CloudEndpoint { Identity, ControlPlane };
struct CloudConnection {
    CloudProvider provider=CloudProvider::AWS;
    std::string profile,region,tenant,client;
};
class CloudPreflightResults {
public:
    const DiagnosticSnapshot& get(CloudEndpoint endpoint) const{return results_[index(endpoint)];}
    void set(CloudEndpoint endpoint,const DiagnosticSnapshot& result){results_[index(endpoint)]=result;}
    void clear(){results_={};}
private:
    static size_t index(CloudEndpoint endpoint){return endpoint==CloudEndpoint::ControlPlane?1:0;}
    std::array<DiagnosticSnapshot,2> results_{};
};
bool valid_cloud_region(const std::string&);
bool valid_cloud_guid(const std::string&);
std::string cloud_endpoint(const CloudConnection&,CloudEndpoint);
bool cloud_config_ready(const CloudConnection&);
struct AzureDeviceEndpoints {
    std::string authorization, token;
    bool valid()const{return !authorization.empty()&&!token.empty();}
};
AzureDeviceEndpoints azure_device_endpoints(const CloudConnection&);
bool azure_verification_uri(const std::string&);

struct AzureResourceRow {std::string name,type,location;};
struct AzureReadView {
    std::vector<AzureResourceRow> rows;
    std::string notice;
    bool partial=false;
    size_t selected=0;
};
bool valid_azure_group(const std::string&);
std::string azure_group_url(const std::string& subscription,const std::string& group);
bool parse_azure_resource_page(const std::string&,AzureReadView&);
unsigned azure_token_lifetime(const std::string&);
const char* cloud_endpoint_label(CloudProvider,CloudEndpoint);
}
