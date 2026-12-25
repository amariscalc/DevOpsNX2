#pragma once
#include <string_view>
namespace devops {
enum class IntegrationKind { GitHub, GitHubActions, ChromiumNX2 };
struct IntegrationDescriptor { IntegrationKind kind; std::string_view name, purpose; bool available; };
constexpr IntegrationDescriptor integration_descriptors[]={
    {IntegrationKind::GitHub,"GitHub","Public repository metadata (no authentication)",true},
    {IntegrationKind::GitHubActions,"GitHub Actions","Public workflow runs, jobs and steps (read-only)",true},
    {IntegrationKind::ChromiumNX2,"Chromium NX2","External browser handoff adapter",false}
};
constexpr const IntegrationDescriptor* integration_for_service(std::string_view name){
    for(const auto& entry:integration_descriptors)if(entry.name==name)return &entry;
    return nullptr;
}
}
