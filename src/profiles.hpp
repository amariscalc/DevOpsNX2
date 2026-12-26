#pragma once
#include <cstddef>
#include <string>
#include <optional>
#include <vector>
namespace devops {
struct Environment {std::string id,name; unsigned color; bool critical;};
struct Profile { std::string name, service, environment; std::string host{}; unsigned port=0; std::string cloud_region{},cloud_tenant{},cloud_client{}; };
extern const std::vector<std::string> services;
const std::vector<Environment>& default_environments();
const std::vector<unsigned>& environment_colors();
bool valid_environment_name(const std::string&);
std::string legacy_environment(const std::string&);
unsigned default_port(const std::string& service);
bool valid_host(const std::string& host);
class ProfileStore {
public:
    static constexpr size_t limit=16, environment_limit=64;
    ProfileStore(): environments_(default_environments()) {}
    bool load(const std::string& path, std::string& error);
    bool save(const std::string& path, std::string& error) const;
    bool upsert(size_t index, const Profile& profile, std::string& error);
    bool erase(size_t index);
    bool add_environment(const std::string& name,std::string& error);
    bool update_environment(size_t index,const std::string& name,unsigned color,bool critical,std::string& error);
    bool erase_environment(size_t index,std::string& error);
    size_t count_environment(const std::string& id) const;
    const Environment* environment(const std::string& id) const;
    std::string environment_name(const std::string& id) const;
    const std::vector<Environment>& environments() const { return environments_; }
    const std::vector<Profile>& items() const { return items_; }
    bool writable() const { return writable_; }
private:
    std::vector<Profile> items_;
    std::vector<Environment> environments_;
    bool writable_=true;
};
class ProfileBrowser {
public:
    static constexpr size_t page_size=4;
    size_t filter() const { return filter_; }
    const std::string& environment_filter() const { return environment_; }
    size_t cursor() const { return cursor_; }
    size_t page_start() const { return (cursor_/page_size)*page_size; }
    std::vector<size_t> visible(const ProfileStore&) const;
    std::optional<size_t> selected(const ProfileStore&) const;
    void set_filter(size_t value);
    void cycle_filter(int delta);
    void set_environment(const ProfileStore&,const std::string& id);
    void cycle_environment(const ProfileStore&,int delta);
    void move(const ProfileStore&,int delta);
    void clamp(const ProfileStore&);
    void select_row(const ProfileStore&,size_t position);
    void select_index(const ProfileStore&,size_t index);
private:
    size_t filter_=0,cursor_=0;
    std::string environment_;
};
bool valid_profile(const Profile& profile, std::string& error);
}
