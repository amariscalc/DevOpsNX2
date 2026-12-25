#pragma once
#include "cloud_inventory.hpp"
namespace devops {
enum class CloudEndpoint { Identity, ControlPlane };
struct CloudConnection {
    CloudProvider provider=CloudProvider::AWS;
    std::string profile,region,tenant,client;
};
bool valid_cloud_region(const std::string&);
bool valid_cloud_guid(const std::string&);
std::string cloud_endpoint(const CloudConnection&,CloudEndpoint);
bool cloud_config_ready(const CloudConnection&);
const char* cloud_endpoint_label(CloudProvider,CloudEndpoint);
}
