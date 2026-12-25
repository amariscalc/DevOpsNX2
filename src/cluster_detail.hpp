#pragma once
#include "cluster_live.hpp"
namespace devops {
struct DetailField {std::string label,value;};
struct DetailState {
    LivePhase phase=LivePhase::Idle;
    long http=0;
    std::string name;
    std::vector<DetailField> fields;
};
std::string detail_path(const LiveQuery&,const std::string& name);
bool parse_resource_table(const LiveQuery&,const std::string& name,const std::string& body,std::vector<DetailField>& out);
}
