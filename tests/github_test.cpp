#include "github_lookup.hpp"
#include <cassert>
#include <iostream>
using namespace devops;
int main(){
    assert(valid_repo_target("amariscalc/DevOpsNX2"));
    for(auto invalid:{"https://example.com/a","owner/../repo","owner/..","owner/a?b","owner/a#b","owner/a/b","owner/","/repo","-owner/repo","owner./repo","owner/a%2f"})
        assert(!valid_repo_target(invalid));
    std::string json=R"({"full_name":"Demo/Repo","description":"Example \"quote\"","default_branch":"main","language":null,"stargazers_count":42,"forks_count":1,"open_issues_count":0,"private":false,"owner":{"nested":[true,{"a":"b"}]}})";
    RepositoryInfo r;
    assert(parse_repo(json,"demo/repo",r)&&r.stars=="42"&&r.language.empty()&&r.description=="Example \"quote\"");
    assert(!parse_repo(json,"another/repo",r));
    assert(!parse_repo(json+"junk","demo/repo",r));
    auto private_json=json;private_json.replace(private_json.find("false"),5,"true");
    assert(!parse_repo(private_json,"demo/repo",r));
    assert(!parse_repo("{\"full_name\":\"demo/repo\"}","demo/repo",r));
    assert(!parse_repo(std::string(131073,'x'),"demo/repo",r));
    const std::string run=R"({"id":123456789,"name":"Build","head_branch":"main","run_number":12,"event":"push","status":"completed","conclusion":"success","run_started_at":"2024-02-29T23:59:30Z","updated_at":"2024-03-01T00:01:00Z","repository":{"full_name":"Demo/Repo","private":false,"nested":{"ignore":true}},"head_repository":null})";
    auto envelope=[](const std::string& value){return "{\"total_count\":12,\"workflow_runs\":["+value+"]}";};
    WorkflowRuns workflows;
    assert(parse_workflows(envelope(run),"demo/repo",workflows)&&workflows.total=="12"&&workflows.items.size()==1);
    auto item=workflows.items.front();
    assert(item.id=="123456789"&&item.number=="12"&&item.branch=="main"&&item.conclusion=="success"&&workflow_elapsed(item)=="1m 30s");
    item.status="in_progress";assert(workflow_elapsed(item)=="--");
    item.status="completed";item.started="2023-02-29T23:59:30Z";assert(workflow_elapsed(item)=="--");
    item.started="2024-03-01T00:02:00Z";assert(workflow_elapsed(item)=="--");
    assert(!parse_workflows(envelope(run),"demo/other",workflows));
    auto private_run=run;private_run.replace(private_run.find("false"),5,"true");
    assert(!parse_workflows(envelope(private_run),"demo/repo",workflows));
    assert(!parse_workflows(envelope(run)+"]","demo/repo",workflows));
    assert(!parse_workflows(envelope(run+","+run+","+run+","+run+","+run+","+run),"demo/repo",workflows));
    assert(!parse_workflows(std::string(github_actions_body_limit+1,'x'),"demo/repo",workflows));
    assert(!parse_workflows("{\"total_count\":0,\"workflow_runs\":["+run+"]}","demo/repo",workflows));
    assert(parse_workflows("{\"workflow_runs\":[],\"total_count\":0}","demo/repo",workflows)&&workflows.items.empty());
    auto queued=run;queued.replace(queued.find("\"completed\""),11,"\"queued\"");
    queued.replace(queued.find("\"success\""),9,"null");
    assert(parse_workflows(envelope(queued),"demo/repo",workflows)&&workflows.items.front().conclusion.empty());
    const std::string step=R"({"name":"Compile","number":1,"status":"completed","conclusion":"failure","started_at":"2024-12-01T14:00:00Z","completed_at":"2024-12-01T14:01:30Z"})";
    const std::string job=R"({"run_id":123456789,"name":"Build","status":"completed","conclusion":"failure","started_at":"2024-12-01T14:00:00Z","completed_at":"2024-12-01T14:02:00Z","steps":[)"+step+"]}";
    auto jobs_envelope=[](const std::string& value){return "{\"total_count\":6,\"jobs\":["+value+"]}";};
    WorkflowJobs jobs;
    assert(parse_jobs(jobs_envelope(job),"123456789",jobs)&&jobs.total=="6"&&jobs.items.size()==1);
    const auto& j=jobs.items.front();
    assert(j.steps.size()==1&&j.steps[0].conclusion=="failure");
    assert(completed_elapsed(j.status,j.started,j.completed)=="2m 0s");
    assert(completed_elapsed(j.steps[0].status,j.steps[0].started,j.steps[0].completed)=="1m 30s");
    assert(!parse_jobs(jobs_envelope(job),"123456788",jobs));
    assert(!parse_jobs(jobs_envelope(job)+"x","123456789",jobs));
    assert(!parse_jobs(jobs_envelope(job+","+job+","+job+","+job+","+job+","+job),"123456789",jobs));
    assert(!parse_jobs(std::string(github_actions_body_limit+1,'x'),"123456789",jobs));
    assert(!parse_jobs("{\"total_count\":0,\"jobs\":["+job+"]}","123456789",jobs));
    std::string many_steps=step;
    for(size_t n=1;n<=github_step_limit;++n)many_steps+=","+step;
    auto oversized_job=job;oversized_job.replace(oversized_job.find(step),step.size(),many_steps);
    assert(!parse_jobs(jobs_envelope(oversized_job),"123456789",jobs));
    assert(parse_jobs(R"({"total_count":0,"jobs":[]})","123456789",jobs)&&jobs.items.empty());
    assert(parse_jobs(R"({"total_count":1,"jobs":[{"run_id":123456789,"name":"Waiting","status":"queued","conclusion":null,"steps":null}]})","123456789",jobs)&&jobs.items.front().steps.empty());
    for(const auto* id:{"0","012","../1","123?","", "1234567890123456"})assert(!valid_run_id(id));
    assert(!parse_jobs(jobs_envelope(job),"../1",jobs));
    GitHubLookup g;
    g.start("a/b",nullptr);
    assert(!g.active()&&!g.state().complete&&!g.state().message.empty());
    g.clear();assert(g.state().message.empty());
    g.start("bad URL",nullptr);assert(!g.active());
    g.start("a/b",nullptr,GitHubView::Actions);assert(!g.active()&&!g.state().complete&&g.state().workflows.items.empty());
    g.start("a/b",nullptr,GitHubView::Jobs,"../1");assert(!g.active()&&!g.state().complete);
    g.start("a/b",nullptr,GitHubView::Jobs,"123456789");assert(!g.active()&&!g.state().complete);
    std::cout<<"GitHub repository, runs, jobs, steps, timing and fail-closed checks passed\n";
}
