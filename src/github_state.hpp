#pragma once
#include <string>
#include <vector>
#include <cstddef>
namespace devops {
struct RepositoryInfo {
    std::string name, description, branch, language;
    std::string stars, forks, issues;
};
enum class GitHubView { Repository, Actions, Jobs };
constexpr std::size_t github_run_limit=5;
constexpr std::size_t github_job_limit=5;
constexpr std::size_t github_step_limit=200;
constexpr std::size_t github_actions_body_limit=512*1024;
struct WorkflowRun {
    std::string name, branch, number, event, status, conclusion, started, updated, id;
};
struct WorkflowRuns {
    std::string total;
    std::vector<WorkflowRun> items;
};
struct WorkflowStep {
    std::string name, number, status, conclusion, started, completed;
};
struct WorkflowJob {
    std::string name, status, conclusion, started, completed;
    std::vector<WorkflowStep> steps;
};
struct WorkflowJobs {
    std::string total;
    std::vector<WorkflowJob> items;
};
struct GitHubState {
    bool busy=false, complete=false;
    long status=0;
    std::string message;
    RepositoryInfo repo;
    WorkflowRuns workflows;
    WorkflowJobs jobs;
};
enum class RunFilter { All, Success, Active, NeedsReview, Other };
constexpr size_t run_filter_count=5;
const char* run_filter_label(RunFilter);
RunFilter run_category(const WorkflowRun&);
std::vector<size_t> visible_run_indices(const GitHubState&,RunFilter);
struct StepProgress {size_t total=0,completed=0,success=0,failed=0,other_completed=0;};
StepProgress step_progress(const WorkflowJob&);
std::string workflow_outcome(const std::string& status,const std::string& conclusion);
bool valid_run_id(const std::string&);
std::string completed_elapsed(const std::string& status,const std::string& started,const std::string& completed);
bool parse_jobs(const std::string&,const std::string& run_id,WorkflowJobs&);
bool valid_repo_target(const std::string&);
std::string workflow_elapsed(const WorkflowRun&);
bool parse_workflows(const std::string&,const std::string& target,WorkflowRuns&,bool allow_private=false);
bool parse_repo(const std::string&,const std::string& target,RepositoryInfo&,bool allow_private=false);
}
