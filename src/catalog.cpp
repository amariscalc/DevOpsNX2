#include "catalog.hpp"
namespace devops {
const std::vector<CommandGroup>& command_catalog() {
    static const std::vector<CommandGroup> catalog{
        {"AWS",{
            {"aws --version","Display the official CLI version.","AWS CLI installed","aws-cli/2.x"},
            {"aws sts get-caller-identity","Display the active IAM identity.","Authenticated AWS CLI session","Account: 000000000000 (fictional)"},
        }},
        {"Azure",{
            {"az version","Display the Azure CLI version.","Azure CLI installed","azure-cli: 2.x"},
            {"az account show","Display the selected Azure subscription.","Authenticated Azure CLI session","name: Demo subscription (fictional)"},
        }},
        {"OpenShift",{
            {"oc version --client","Display the OpenShift client version.","OpenShift CLI installed","Client Version: 4.x"},
            {"oc whoami","Display the current OpenShift identity.","Authenticated OpenShift CLI session","demo-user (fictional)"},
            {"oc project -q","Display the selected OpenShift project name.","Configured OpenShift CLI context","demo-project (fictional)"},
        }},
        {"Kubernetes",{
            {"kubectl version --client","Display the Kubernetes client version.","kubectl installed","Client Version: v1.x"},
            {"kubectl config current-context","Display the locally selected context.","Configured kubeconfig","demo-context (fictional)"},
        }}
    };
    return catalog;
}
const CommandReference* find_reference(const std::string& command) {
    for(const auto& group:command_catalog()) for(const auto& ref:group.commands) if(ref.command==command) return &ref;
    return nullptr;
}
std::vector<std::string> reference_lines(const CommandReference& r) {
    return {"OFFLINE REFERENCE - not executed",r.command,r.purpose,"Requires: "+r.requirement,"Illustrative output: "+r.sample,"No cloud connection or credentials were used."};
}
}
