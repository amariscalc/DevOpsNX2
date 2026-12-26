#pragma once
#include <string>
#include <vector>
#include <cstddef>
namespace devops {
enum class CloudProvider { AWS, Azure };
struct CloudResource {std::string kind,name,location,state;};
struct CloudSnapshot {
    CloudProvider provider=CloudProvider::AWS;
    std::string profile;
    std::vector<CloudResource> items;
    bool demo=false;
};
constexpr size_t cloud_snapshot_limit=64*1024,cloud_row_limit=256;
const char* cloud_provider_name(CloudProvider);
std::vector<std::string> cloud_kinds(CloudProvider);
bool parse_cloud_inventory(const std::string&,CloudProvider,const std::string& profile,CloudSnapshot&,std::string& notice);
bool load_cloud_inventory(const std::string&,CloudProvider,const std::string& profile,CloudSnapshot&,std::string& notice);
CloudSnapshot demo_cloud(CloudProvider);
class CloudBrowser {
public:
    void replace(CloudSnapshot);
    bool search(const std::string&);
    void next_state();
    void reset_filters();
    const std::string& query() const{return query_;}
    const char* state() const;
    bool filtered() const{return kind_||state_||!query_.empty();}
    void move_kind(int);
    void move(int);
    void move_page(int);
    bool inspect();
    bool inspecting() const{return inspecting_;}
    void close_detail(){inspecting_=false;}
    static constexpr size_t page_size=4;
    size_t kind_index() const{return kind_;}
    size_t selected() const{return selected_;}
    const CloudSnapshot& snapshot() const{return data_;}
    std::vector<const CloudResource*> rows() const;
private:
    bool inspecting_=false;
    CloudSnapshot data_;
    std::string query_;
    size_t state_=0;
    size_t kind_=0,selected_=0;
};
}
