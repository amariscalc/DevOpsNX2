#pragma once
#include <array>
#include <cstddef>
#include <string>
namespace devops {
// Scoped, non-copyable, RAM-only credential. Never pass it to the UI or logger.
void wipe_bytes(void* data,std::size_t count) noexcept;
class GitHubSession {
public:
    static constexpr std::size_t max_token=255;
    GitHubSession()=default;
    ~GitHubSession(){clear();}
    GitHubSession(const GitHubSession&)=delete;
    GitHubSession& operator=(const GitHubSession&)=delete;
    bool assign(const std::string& target,const char* token,std::size_t length);
    void clear() noexcept;
    bool active() const noexcept {return secret_[0]!=0;}
    bool matches(const std::string& target) const noexcept;
    const char* bearer_for(const std::string& target) const noexcept{return matches(target)?secret_.data():nullptr;}
private:
    std::array<char,max_token+1> secret_{};
    std::string target_;
};
}
