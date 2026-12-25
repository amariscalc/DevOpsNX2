#pragma once
#include "core.hpp"
#include <curl/curl.h>
namespace devops {
Lines network_status();
Lines runtime_status();
class TlsProbe {
public:
    TlsProbe() = default;
    ~TlsProbe() { reset(); }
    TlsProbe(const TlsProbe&) = delete;
    TlsProbe& operator=(const TlsProbe&) = delete;
    bool start(const char* ca_path, Lines& messages, bool allow_sync_dns=false);
    bool active() const { return active_; }
    // Returns true once the request completes or fails; output is then final.
    bool tick(Lines& output);
    bool cancel(Lines& output);
    std::string phase() const;
private:
    CURL* easy_ = nullptr;
    CURLM* multi_ = nullptr;
    bool attached_ = false, active_ = false;
    char error_[CURL_ERROR_SIZE]{};
    void reset();
    Lines finish(CURLcode result) const;
};
}
