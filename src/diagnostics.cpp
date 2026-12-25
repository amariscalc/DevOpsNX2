#include "diagnostics.hpp"
#include <curl/curl.h>
#include <cstdio>
#ifdef __SWITCH__
#include <switch.h>
#include <arpa/inet.h>
#endif
namespace devops {
Lines network_status() {
#ifdef __SWITCH__
    struct in_addr addr{};
    Result rc = nifmInitialize(NifmServiceType_User);
    if (R_FAILED(rc)) return {"Network information service unavailable."};
    u32 raw = 0;
    rc = nifmGetCurrentIpAddress(&raw);
    nifmExit();
    if (R_FAILED(rc)) return {"Local IPv4 unavailable. Check Internet settings."};
    addr.s_addr = raw;
    if (addr.s_addr == 0 || addr.s_addr == INADDR_NONE)
        return {"Local IPv4 unavailable. Check Internet settings."};
    char ip[INET_ADDRSTRLEN]{};
    if (!inet_ntop(AF_INET, &addr, ip, sizeof(ip))) return {"IPv4 unavailable."};
    return {std::string("Local IPv4: ") + ip, "Run tls to test DNS, TCP and verified TLS."};
#else
    return {"Desktop environment. Switch 2 network services unavailable."};
#endif
}
static size_t discard(char*, size_t size, size_t count, void*) { return size * count; }
static std::string ms(const char* name, double value) {
    return std::string(name) + ": " + std::to_string(static_cast<long>(value * 1000)) + " ms";
}
Lines https_check(const char* ca_path) {
    FILE* file = std::fopen(ca_path, "rb");
    if (!file) return {"CA bundle missing. Rebuild with switch2.sh. TLS not attempted."};
    std::fclose(file);
    CURL* h = curl_easy_init();
    if (!h) return {"Unable to initialize curl."};
    char error[CURL_ERROR_SIZE]{};
    curl_easy_setopt(h, CURLOPT_ERRORBUFFER, error);
    curl_easy_setopt(h, CURLOPT_URL, "https://example.com/");
    curl_easy_setopt(h, CURLOPT_NOBODY, 1L);
    curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, discard);
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 2L);
    curl_easy_setopt(h, CURLOPT_SSLVERSION, CURL_SSLVERSION_TLSv1_2);
    curl_easy_setopt(h, CURLOPT_CAINFO, ca_path);
    curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L);
    curl_easy_setopt(h, CURLOPT_PROXY, "");
    curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT_MS, 5000L);
    curl_easy_setopt(h, CURLOPT_TIMEOUT_MS, 8000L);
    curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
    const CURLcode result = curl_easy_perform(h);
    long status = 0; double dns = 0, tcp = 0, tls = 0;
    curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &status);
    curl_easy_getinfo(h, CURLINFO_NAMELOOKUP_TIME, &dns);
    curl_easy_getinfo(h, CURLINFO_CONNECT_TIME, &tcp);
    curl_easy_getinfo(h, CURLINFO_APPCONNECT_TIME, &tls);
    Lines out{"Target: https://example.com/ (HEAD; no credentials)"};
    if (result == CURLE_OK) {
        out.push_back("TLS certificate and hostname verified.");
        out.push_back("HTTP status: " + std::to_string(status));
    } else {
        out.push_back(std::string("HTTPS failed: ") + curl_easy_strerror(result));
        if (error[0]) out.emplace_back(error);
    }
    if (dns > 0) out.push_back(ms("DNS elapsed", dns));
    if (tcp > 0) out.push_back(ms("TCP elapsed", tcp));
    if (tls > 0) out.push_back(ms("TLS elapsed", tls));
    curl_easy_cleanup(h);
    return out;
}
}
