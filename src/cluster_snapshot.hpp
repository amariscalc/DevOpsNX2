#pragma once
#include <string>
#include <vector>
#include <cstddef>
namespace devops {
enum class ResourceKind { Pods, Deployments, Services, Routes, PVCs, ConfigMaps, Secrets };
constexpr size_t cluster_kind_count=7;
enum class ResourceAccess { Unknown, Listed, Forbidden, Unavailable };
struct ClusterAccess {std::string space;ResourceKind kind;ResourceAccess state;};
struct ClusterResource {
    ResourceKind kind;
    std::string space,name,status;
    unsigned ready=0,total=0;
    std::string detail={},secondary={},tertiary={};
};
struct ClusterSnapshot {
    std::vector<std::string> namespaces;
    std::vector<ClusterResource> items;
    bool demo=false;
    std::vector<ClusterAccess> access;
};
constexpr size_t cluster_snapshot_limit=64*1024;
constexpr size_t cluster_resource_limit=256;
bool parse_cluster_snapshot(const std::string& data,ClusterSnapshot& out,std::string& notice);
bool load_cluster_snapshot(const std::string& path,ClusterSnapshot& out,std::string& notice);
ClusterSnapshot demo_cluster();
class ClusterBrowser {
public:
    void replace(ClusterSnapshot next);
    void move_namespace(int delta);
    void move_kind(int delta);
    void move(int delta);
    const ClusterSnapshot& snapshot() const {return snapshot_;}
    ResourceKind kind() const {return kind_;}
    size_t selected() const {return selected_;}
    std::string current_namespace() const;
    size_t namespace_index() const {return namespace_;}
    std::vector<const ClusterResource*> rows() const;
    ResourceAccess access() const;
private:
    ClusterSnapshot snapshot_;
    ResourceKind kind_=ResourceKind::Pods;
    size_t namespace_=0,selected_=0;
};
}
