#include "core.hpp"
#include "catalog.hpp"
#include <algorithm>
namespace devops {
const std::vector<std::string> shortcuts{
    "help", "version", "net", "diagnostics", "tls", "tls sync", "status", "profiles", "catalog", "github", "actions", "cluster", "cloud", "providers", "ssh help", "ssh check", "ssh status", "aws help", "az help", "oc help", "clear", "exit"
};
Reply dispatch(std::string_view line) {
    if (line.size() > 200) return {Action::None, {"Command too long."}};
    if (std::any_of(line.begin(), line.end(), [](unsigned char ch){ return ch < 32 || ch > 126; }))
        return {Action::None, {"Only printable ASCII commands are supported."}};
    auto start = line.find_first_not_of(' ');
    if (start == std::string_view::npos) return {Action::None, {}};
    line = line.substr(start, line.find_last_not_of(' ') - start + 1);
    if (line == "help") return {Action::None, {
        "help       Show available commands", "version    Show app version",
        "net        Show local network state", "diagnostics Open graphical network checks", "tls        Verify HTTPS to example.com", "tls sync   Allow blocking DNS fallback",
        "status     Show runtime and TLS backend", "profiles   Open local profile manager", "ssh check  Verify a lab server identity", "ssh status Show SSH backend", "catalog    Browse offline cloud command references", "github     Browse GitHub repository metadata", "actions    Browse GitHub Actions runs", "cluster    Browse local Kubernetes/OpenShift snapshots", "cloud      Open offline AWS/Azure inventory", "providers  List service modules", "clear      Clear the terminal",
        "exit       Close DevOpsNX2", "Use <provider> help for module details."}};
    if (line == "version") return {Action::None, {"DevOpsNX2 0.3.0 | workspace preview"}};
    if (line == "clear") return {Action::Clear, {}};
    if (line == "exit") return {Action::Exit, {}};
    if (line == "diagnostics") return {Action::Diagnostics, {}};
    if (line == "net") return {Action::Network, {}};
    if (line == "ssh check") return {Action::SSHCheck,{}};
    if (line == "ssh status") return {Action::SSHStatus,{}};
    if (line == "cloud") return {Action::Cloud,{}};
    if (line == "cluster") return {Action::Cluster,{}};
    if (line == "actions") return {Action::Actions,{}};
    if (line == "github") return {Action::GitHub,{}};
    if (line == "catalog") return {Action::Catalog,{}};
    if (line == "profiles") return {Action::Profiles, {}};
    if (line == "status") return {Action::Status, {}};
    if (line == "tls") return {Action::TLS, {}};
    if (line == "tls sync") return {Action::TLSSync, {}};
    if (line == "providers") {
        Lines out{"Modules: SSH identity check; cloud inventory and Azure sign-in check"};
        for (auto& p : providers()) out.emplace_back(std::string(p.name) + " - " + p.description);
        return {Action::None, out};
    }
    if (line == "ssh" || line == "ssh help") return {Action::None, {"SSH transport [lab identity check only; not connected]", "ssh check opens the manual identity check.", "ssh status displays backend information.", "Authentication and interactive sessions are not available."}};
    if (line == "az" || line == "az help") return {Action::None, {"Azure: offline inventory and HTTPS preflight", "Cloud > Azure > Connection > Minus: Entra sign-in check.", "No token cache or authenticated Azure resource operations."}};
    for (auto& p : providers()) {
        if (line == std::string(p.name) + " help" || line == p.name)
            return {Action::None, {std::string(p.description) + " [not connected]",
                std::string("Planned: ") + p.future, "Cloud CLI credentials or sessions are not accepted."}};
    }
    if(const auto* ref=find_reference(std::string(line))) return {Action::None,reference_lines(*ref)};
    return {Action::None, {"Unknown or unavailable command. Type help."}};
}
}
