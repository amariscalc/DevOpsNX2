#pragma once
#include <cstddef>
#include <string>
#include <optional>
#include <vector>
namespace devops {
struct Profile { std::string name, service, environment; };
extern const std::vector<std::string> services, environments;
class ProfileStore {
public:
    static constexpr size_t limit=16;
    bool load(const std::string& path, std::string& error);
    bool save(const std::string& path, std::string& error) const;
    bool upsert(size_t index, const Profile& profile, std::string& error);
    bool erase(size_t index);
    const std::vector<Profile>& items() const { return items_; }
    bool writable() const { return writable_; }
private:
    std::vector<Profile> items_;
    bool writable_=true;
};
// UI selection is expressed as a position in a filtered view, never as a storage index.
class ProfileBrowser {
public:
    static constexpr size_t page_size=4;
    size_t filter() const { return filter_; }
    size_t cursor() const { return cursor_; }
    size_t page_start() const { return (cursor_/page_size)*page_size; }
    std::vector<size_t> visible(const ProfileStore&) const;
    std::optional<size_t> selected(const ProfileStore&) const;
    void set_filter(size_t value);
    void cycle_filter(int delta);
    void move(const ProfileStore&,int delta);
    void clamp(const ProfileStore&);
    void select_row(const ProfileStore&,size_t position);
    void select_index(const ProfileStore&,size_t index);
private:
    size_t filter_=0,cursor_=0;
};
bool valid_profile(const Profile& profile, std::string& error);
}
