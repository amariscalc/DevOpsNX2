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
const char* cloud_endpoint_label(CloudProvider,CloudEndpoint);
}
