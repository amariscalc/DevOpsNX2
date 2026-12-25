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
    const std::string run=R"({"name":"Build","head_branch":"main","run_number":12,"event":"push","status":"completed","conclusion":"success","run_started_at":"2024-02-29T23:59:30Z","updated_at":"2024-03-01T00:01:00Z","repository":{"full_name":"Demo/Repo","private":false,"nested":{"ignore":true}},"head_repository":null})";
    auto envelope=[](const std::string& value){return "{\"total_count\":12,\"workflow_runs\":["+value+"]}";};
    WorkflowRuns workflows;
    assert(parse_workflows(envelope(run),"demo/repo",workflows)&&workflows.total=="12"&&workflows.items.size()==1);
    auto item=workflows.items.front();
    assert(item.number=="12"&&item.branch=="main"&&item.conclusion=="success"&&workflow_elapsed(item)=="1m 30s");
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
    GitHubLookup g;
    g.start("a/b",nullptr);
    assert(!g.active()&&!g.state().complete&&!g.state().message.empty());
    g.clear();assert(g.state().message.empty());
    g.start("bad URL",nullptr);assert(!g.active());
    g.start("a/b",nullptr,GitHubView::Actions);assert(!g.active()&&!g.state().complete&&g.state().workflows.items.empty());
    std::cout<<"GitHub repository and Actions parsing, elapsed estimate and fail-closed checks passed\n";
}
