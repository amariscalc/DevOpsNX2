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
    GitHubLookup g;
    g.start("a/b",nullptr);
    assert(!g.active()&&!g.state().complete&&!g.state().message.empty());
    g.clear();assert(g.state().message.empty());
    g.start("bad URL",nullptr);assert(!g.active());
    std::cout<<"GitHub input, parsing and fail-closed checks passed\n";
}
