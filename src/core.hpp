#pragma once
#include <string>
#include <string_view>
#include <vector>

namespace devops {
using Lines = std::vector<std::string>;
enum class Action { None, Clear, Exit, Network, TLS, TLSSync, Status, Profiles, SSHCheck, SSHStatus, Catalog, Diagnostics, GitHub, Actions, Cluster, Cloud };
struct Reply { Action action; Lines lines; };
Reply dispatch(std::string_view command);
struct Provider { const char* name; const char* description; const char* future; };
const std::vector<Provider>& providers();
extern const std::vector<std::string> shortcuts;
}
