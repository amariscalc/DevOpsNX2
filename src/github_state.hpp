#pragma once
#include <string>
namespace devops {
struct RepositoryInfo {
    std::string name, description, branch, language;
    std::string stars, forks, issues;
};
struct GitHubState {
    bool busy=false, complete=false;
    long status=0;
    std::string message;
    RepositoryInfo repo;
};
bool valid_repo_target(const std::string&);
bool parse_repo(const std::string&,const std::string& target,RepositoryInfo&);
}
