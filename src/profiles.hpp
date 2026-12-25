#pragma once
#include <cstddef>
#include <string>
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
bool valid_profile(const Profile& profile, std::string& error);
}
