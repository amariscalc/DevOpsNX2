#include "core.hpp"
#include "catalog.hpp"
#include <cstdlib>
#include <iostream>
using namespace devops;
void check(bool yes) { if(!yes) std::exit(1); }
int main() {
    check(dispatch("help").lines.size()>=5);
    check(dispatch(" net ").action==Action::Network);
    check(dispatch("diagnostics").action==Action::Diagnostics);
    check(dispatch("tls").action==Action::TLS);
    check(dispatch("tls sync").action==Action::TLSSync);
    check(dispatch("status").action==Action::Status);
    check(dispatch("github").action==Action::GitHub);
    check(dispatch("actions").action==Action::Actions);
    check(dispatch("cluster").action==Action::Cluster);
    check(dispatch("cloud").action==Action::Cloud);
    check(dispatch("catalog").action==Action::Catalog);
    check(dispatch("profiles").action==Action::Profiles);
    check(dispatch("ssh check").action==Action::SSHCheck);
    check(dispatch("ssh status").action==Action::SSHStatus);
    check(dispatch("clear").action==Action::Clear);
    check(dispatch("exit").action==Action::Exit);
    check(dispatch("providers").lines.size()==6);
    check(dispatch("aws help").lines[0].find("not connected")!=std::string::npos);
    check(find_reference("aws sts get-caller-identity")!=nullptr);
    check(dispatch("aws sts get-caller-identity").lines[0]=="OFFLINE REFERENCE - not executed");
    check(dispatch("aws sts get-caller-identity --profile test").lines.size()==1);
    check(command_catalog().size()==4);
    check(dispatch("oc get pods").action==Action::None);
    check(dispatch("aws secret").lines.size()==1);
    check(dispatch("net;tls").action==Action::None);
    check(dispatch("net\n").action==Action::None);
    check(dispatch(std::string(201,'a')).action==Action::None);
    check(dispatch("   ").lines.empty());
    std::cout<<"28 core checks passed\n";
}
