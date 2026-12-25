#pragma once
#include "core.hpp"
#include <chrono>
#include <string>
#ifdef DEVOPS_HAVE_SSH2
#include <libssh2.h>
#endif
namespace devops {
bool valid_lab_ipv4(const std::string& ip);
bool valid_sha256_pin(const std::string& pin);
std::string fingerprint_sha256(const unsigned char* hash32);
bool fingerprint_matches(const unsigned char* hash32,const std::string& pin);
Lines ssh_runtime();
class SshProbe {
public:
    ~SshProbe() { reset(); }
    SshProbe()=default;
    SshProbe(const SshProbe&)=delete;
    SshProbe& operator=(const SshProbe&)=delete;
    bool start(const std::string& ip,const std::string& pin,Lines& output);
    bool tick(Lines& output);
    bool cancel(Lines& output);
    bool active() const { return state_!=0; }
    std::string phase() const;
private:
    int state_=0, fd_=-1;
    std::string expected_;
    std::chrono::steady_clock::time_point deadline_;
#ifdef DEVOPS_HAVE_SSH2
    LIBSSH2_SESSION* session_=nullptr;
    bool initialized_=false;
#endif
    void reset();
};
}
