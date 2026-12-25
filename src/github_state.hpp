#pragma once
#include <string>
#include <vector>
#include <cstddef>
namespace devops {
struct RepositoryInfo {
    std::string name, description, branch, language;
    std::string stars, forks, issues;
};
enum class GitHubView { Repository, Actions };
constexpr std::size_t github_run_limit=5;
constexpr std::size_t github_actions_body_limit=512*1024;
struct WorkflowRun {
    std::string name, branch, number, event, status, conclusion, started, updated;
};
struct WorkflowRuns {
    std::string total;
    std::vector<WorkflowRun> items;
};
struct GitHubState {
    bool busy=false, complete=false;
    long status=0;
    std::string message;
    RepositoryInfo repo;
    WorkflowRuns workflows;
};
bool valid_repo_target(const std::string&);
std::string workflow_elapsed(const WorkflowRun&);
bool parse_workflows(const std::string&,const std::string& target,WorkflowRuns&);
bool parse_repo(const std::string&,const std::string& target,RepositoryInfo&);
}
