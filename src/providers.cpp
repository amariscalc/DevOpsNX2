#include "core.hpp"
namespace devops {
const std::vector<Provider>& providers() {
    static const std::vector<Provider> items{
        {"ssh", "SSH transport (lab identity check)", "Host-key verification and interactive sessions"},
        {"aws", "Amazon Web Services", "Temporary AWS identity and signed API requests"},
        {"az", "Microsoft Azure / identity check", "Authenticated read-only resource queries"},
        {"oc", "OpenShift / Kubernetes", "Authorized read-only API access and logs"},
        {"kubectl", "Kubernetes alias", "Authorized read-only API access"}
    };
    return items;
}
}
