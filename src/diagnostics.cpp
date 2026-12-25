#include "diagnostics.hpp"
#include <cstdio>
#include <utility>
#ifdef __SWITCH__
#include <switch.h>
#include <arpa/inet.h>
#endif
namespace devops {
Lines network_status() {
#ifdef __SWITCH__
    Result rc = nifmInitialize(NifmServiceType_User);
    if (R_FAILED(rc)) return {"Network information service unavailable."};
    u32 raw = 0;
    rc = nifmGetCurrentIpAddress(&raw);
    nifmExit();
    if (R_FAILED(rc)) return {"Local IPv4 unavailable. Check Internet settings."};
    struct in_addr addr{}; addr.s_addr = raw;
    if (addr.s_addr == 0 || addr.s_addr == INADDR_NONE)
        return {"Local IPv4 unavailable. Check Internet settings."};
    char ip[INET_ADDRSTRLEN]{};
    if (!inet_ntop(AF_INET, &addr, ip, sizeof(ip))) return {"IPv4 unavailable."};
    return {std::string("Local IPv4: ") + ip, "Run tls to test DNS, TCP and verified TLS."};
#else
    return {"Desktop environment. Switch 2 network services unavailable."};
#endif
}
Lines runtime_status() {
    const auto* info = curl_version_info(CURLVERSION_NOW);
    if (!info) return {"curl runtime information unavailable."};
    return {std::string("libcurl: ") + (info->version ? info->version : "unknown"),
            std::string("TLS backend: ") + (info->ssl_version ? info->ssl_version : "unavailable"),
            std::string("Async DNS: ") + ((info->features & CURL_VERSION_ASYNCHDNS) ? "yes" : "no"),
            "HTTPS certificate and hostname checks: required",
            "Endpoint: example.com (fixed; read-only HEAD)",
            "Cloud modules: planned; no credentials required"};
}
static size_t discard(char*, size_t size, size_t count, void*) { return size * count; }
static std::string ms(const char* name, double value) {
    return std::string(name) + ": " + std::to_string(static_cast<long>(value * 1000)) + " ms";
}
void TlsProbe::reset() {
    if (attached_ && multi_ && easy_) curl_multi_remove_handle(multi_,easy_);
    attached_=false;
    if (easy_) curl_easy_cleanup(easy_);
    if (multi_) curl_multi_cleanup(multi_);
    easy_=nullptr; multi_=nullptr; active_=false; error_[0]=0;
}
bool TlsProbe::start(const char* ca_path, Lines& messages, bool allow_sync_dns) {
    return start_url("https://example.com/",ca_path,messages,allow_sync_dns);
}
bool TlsProbe::start_cloud(const CloudConnection& config,CloudEndpoint endpoint,const char* ca,Lines& messages){
    if(active_){messages={"TLS check already active."};return false;}
    const auto url=cloud_endpoint(config,endpoint);
    if(url.empty()){messages={"Activate a matching profile and select a supported region."};unavailable(messages.front());return false;}
    return start_url(url,ca,messages,false);
}
bool TlsProbe::start_url(const std::string& url,const char* ca_path, Lines& messages, bool allow_sync_dns) {
    messages.clear();
    if (active_) { messages={"TLS check already active."}; return false; }
    snapshot_=DiagnosticSnapshot{};target_=url;
    auto reject=[&](Lines reason) {
        messages=std::move(reason); unavailable(messages.front()); return false;
    };
    FILE* file=ca_path?std::fopen(ca_path,"rb"):nullptr;
    if (!file) return reject({"CA bundle missing. TLS not attempted."});
    bool has_data=std::fgetc(file)!=EOF; std::fclose(file);
    if (!has_data) return reject({"CA bundle empty. TLS not attempted."});
    const auto* info=curl_version_info(CURLVERSION_NOW);
    if (!info || !(info->features & CURL_VERSION_SSL)) {
        return reject({"TLS backend unavailable."});
    }
    // Do not block the render loop on a synchronous resolver.
    const bool async_dns=bool(info->features & CURL_VERSION_ASYNCHDNS);
    if (!async_dns && !allow_sync_dns) {
        return reject({"Async DNS unavailable in this curl build.",
                  "Use tls sync for an explicit blocking-DNS fallback."});
    }
    easy_=curl_easy_init(); multi_=curl_multi_init();
    if (!easy_ || !multi_) { reset(); return reject({"Unable to initialize curl."}); }
    CURLcode rc=CURLE_OK;
    auto option=[&](CURLoption key, auto value) {
        if (rc==CURLE_OK) rc=curl_easy_setopt(easy_,key,value);
    };
    option(CURLOPT_ERRORBUFFER,error_);
    option(CURLOPT_URL,target_.c_str());
    option(CURLOPT_NOBODY,1L);
    option(CURLOPT_WRITEFUNCTION,discard);
    option(CURLOPT_SSL_VERIFYPEER,1L);
    option(CURLOPT_SSL_VERIFYHOST,2L);
    option(CURLOPT_SSLVERSION,CURL_SSLVERSION_TLSv1_2);
    option(CURLOPT_CAINFO,ca_path);
    option(CURLOPT_FOLLOWLOCATION,0L);
    option(CURLOPT_PROXY,"");
    option(CURLOPT_NETRC,long(CURL_NETRC_IGNORED));
    option(CURLOPT_VERBOSE,0L);
    option(CURLOPT_CONNECTTIMEOUT_MS,5000L);
    option(CURLOPT_TIMEOUT_MS,8000L);
    option(CURLOPT_NOSIGNAL,1L);
    if (rc!=CURLE_OK) { reset(); return reject({std::string("TLS configuration failed: ")+curl_easy_strerror(rc)}); }
    const auto mrc=curl_multi_add_handle(multi_,easy_);
    if (mrc!=CURLM_OK) { reset(); return reject({std::string("Unable to start HTTPS: ")+curl_multi_strerror(mrc)}); }
    attached_=true; active_=true;
    snapshot_.state=CheckState::Running; snapshot_.phase="DNS / CONNECT"; snapshot_.message="Checking the fixed HTTPS endpoint.";
    messages={"Checking "+target_+" via verified HTTPS. B cancels."};
    if(!async_dns) messages.push_back("WARNING: DNS may block the UI until the resolver returns.");
    return true;
}
void TlsProbe::unavailable(const std::string& message) {
    if(active_) return;
    snapshot_=DiagnosticSnapshot{};
    snapshot_.state=CheckState::Unavailable; snapshot_.phase="Unavailable"; snapshot_.message=message;
}
void TlsProbe::sample() {
    if(!easy_) return;
    auto time=[&](CURLINFO key) {
        double seconds=0;
        return curl_easy_getinfo(easy_,key,&seconds)==CURLE_OK&&seconds>0
            ? static_cast<long>(seconds*1000) : -1L;
    };
    snapshot_.dns_ms=time(CURLINFO_NAMELOOKUP_TIME);
    snapshot_.tcp_ms=time(CURLINFO_CONNECT_TIME);
    snapshot_.tls_ms=time(CURLINFO_APPCONNECT_TIME);
    snapshot_.total_ms=time(CURLINFO_TOTAL_TIME);
    curl_easy_getinfo(easy_,CURLINFO_RESPONSE_CODE,&snapshot_.http_status);
    snapshot_.phase=phase();
}
std::string TlsProbe::phase() const {
    if (!active_) return "IDLE";
    double dns=0, tcp=0, tls=0;
    curl_easy_getinfo(easy_,CURLINFO_NAMELOOKUP_TIME,&dns);
    curl_easy_getinfo(easy_,CURLINFO_CONNECT_TIME,&tcp);
    curl_easy_getinfo(easy_,CURLINFO_APPCONNECT_TIME,&tls);
    return tls>0?"HTTPS / RESPONSE":tcp>0?"TLS HANDSHAKE":dns>0?"TCP CONNECT":"DNS / CONNECT";
}
Lines TlsProbe::finish(CURLcode result) const {
    long status=0; double dns=0,tcp=0,tls=0,total=0;
    curl_easy_getinfo(easy_,CURLINFO_RESPONSE_CODE,&status);
    curl_easy_getinfo(easy_,CURLINFO_NAMELOOKUP_TIME,&dns);
    curl_easy_getinfo(easy_,CURLINFO_CONNECT_TIME,&tcp);
    curl_easy_getinfo(easy_,CURLINFO_APPCONNECT_TIME,&tls);
    curl_easy_getinfo(easy_,CURLINFO_TOTAL_TIME,&total);
    Lines out{"Target: "+target_+" (HEAD; no credentials)"};
    if (result==CURLE_OK) {
        out.push_back("TLS certificate and hostname verified.");
        out.push_back("HTTP status: "+std::to_string(status));
    } else {
        out.push_back("HTTPS failed ("+std::to_string(int(result))+"): "+curl_easy_strerror(result));
        if (error_[0]) out.emplace_back(error_);
    }
    if (dns>0) out.push_back(ms("DNS elapsed",dns));
    if (tcp>0) out.push_back(ms("TCP elapsed",tcp));
    if (tls>0) out.push_back(ms("TLS elapsed",tls));
    out.push_back(ms("Total",total));
    return out;
}
bool TlsProbe::tick(Lines& output) {
    if (!active_) return false;
    int running=0;
    CURLMcode rc=curl_multi_perform(multi_,&running);
    sample();
    if (rc==CURLM_CALL_MULTI_PERFORM) return false;
    if (rc!=CURLM_OK) {
        output={std::string("HTTPS event loop failed: ")+curl_multi_strerror(rc)};
        snapshot_.state=CheckState::Failed; snapshot_.phase="Event loop failed"; snapshot_.message=output.front();
        reset(); return true;
    }
    int queued=0;
    while (auto* message=curl_multi_info_read(multi_,&queued)) {
        if (message->msg==CURLMSG_DONE && message->easy_handle==easy_) {
            output=finish(message->data.result);
            const auto code=message->data.result;
            snapshot_.curl_code=int(code);
            snapshot_.state=code==CURLE_OK?CheckState::Complete:CheckState::Failed;
            snapshot_.phase=code==CURLE_OK?"Complete":"Failed";
            snapshot_.message=code==CURLE_OK?"Certificate and hostname verified.":output[1];
            reset(); return true;
        }
    }
    if (!running) { output={"HTTPS ended without a completion result."}; snapshot_.state=CheckState::Failed; snapshot_.phase="Failed"; snapshot_.message=output.front(); reset(); return true; }
    return false;
}
bool TlsProbe::cancel(Lines& output) {
    if (!active_) return false;
    sample(); snapshot_.state=CheckState::Cancelled; snapshot_.phase="Cancelled"; snapshot_.message="HTTPS check cancelled."; reset(); output={"HTTPS check cancelled."}; return true;
}
}
