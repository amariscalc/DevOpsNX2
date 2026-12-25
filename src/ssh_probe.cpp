#include "ssh_probe.hpp"
#include <array>
#ifdef DEVOPS_HAVE_SSH2
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#endif
namespace devops {
bool valid_lab_ipv4(const std::string& ip) {
    std::array<unsigned,4> octets{};
    size_t i=0;
    for(size_t n=0;n<4;++n) {
        size_t start=i; unsigned v=0;
        while(i<ip.size() && ip[i]>='0' && ip[i]<='9') {
            if(i-start>=3) return false;
            v=v*10+unsigned(ip[i++]-'0');
        }
        if(i==start || v>255 || (i-start>1 && ip[start]=='0')) return false;
        octets[n]=v;
        if(n<3) { if(i>=ip.size()||ip[i]!='.') return false; ++i; }
    }
    if(i!=ip.size()) return false;
    return octets[0]==10 || (octets[0]==172 && octets[1]>=16 && octets[1]<=31) || (octets[0]==192 && octets[1]==168);
}
static constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
std::string fingerprint_sha256(const unsigned char* hash) {
    if(!hash) return {};
    std::string out="SHA256:";
    unsigned bits=0, value=0;
    for(size_t i=0;i<32;++i) {
        value=(value<<8)|hash[i]; bits+=8;
        while(bits>=6) { bits-=6; out+=alphabet[(value>>bits)&63u]; }
    }
    if(bits) out+=alphabet[(value<<(6-bits))&63u];
    return out;
}
bool valid_sha256_pin(const std::string& pin) {
    if(pin.size()!=50 || pin.compare(0,7,"SHA256:")!=0) return false;
    for(size_t i=7;i<pin.size();++i) {
        size_t n=0; while(n<64 && alphabet[n]!=pin[i]) ++n;
        if(n==64 || (i==49 && (n&3u))) return false;
    }
    return true;
}
bool fingerprint_matches(const unsigned char* hash,const std::string& pin) {
    if(!hash || !valid_sha256_pin(pin)) return false;
    const auto actual=fingerprint_sha256(hash);
    unsigned difference=0;
    for(size_t i=0;i<pin.size();++i) difference|=unsigned(actual[i]^pin[i]);
    return difference==0;
}
Lines ssh_runtime() {
#ifdef DEVOPS_HAVE_SSH2
    const char* version=libssh2_version(0);
    return {std::string("libssh2: ")+(version?version:"unknown"),
            "SSH lab check: private IPv4 / port 22 / pinned SHA256",
            "No authentication, shell, command execution or file transfer."};
#else
    return {"libssh2 not included in this build.", "Rebuild with switch-libssh2 to enable the lab check."};
#endif
}
void SshProbe::reset() {
#ifdef DEVOPS_HAVE_SSH2
    if(fd_>=0) { shutdown(fd_,SHUT_RDWR); close(fd_); fd_=-1; }
    if(session_) { libssh2_session_free(session_); session_=nullptr; }
    if(initialized_) { libssh2_exit(); initialized_=false; }
#endif
    state_=0; expected_.clear();
}
std::string SshProbe::phase() const {
    return state_==1?"TCP CONNECT":state_==2?"SSH HANDSHAKE":"IDLE";
}
long SshProbe::elapsed_ms() const {
    if(!active()) return last_elapsed_ms_;
    return static_cast<long>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-started_).count());
}
void SshProbe::finish(const char* outcome,Lines& output) {
    last_elapsed_ms_=elapsed_ms();
    outcome_=outcome;
    output.push_back("Elapsed: "+std::to_string(last_elapsed_ms_)+" ms");
    reset();
}
bool SshProbe::start(const std::string& ip,const std::string& pin,Lines& out) {
    if(active()) { out={"SSH identity check already active."}; return false; }
    outcome_="NOT STARTED"; last_elapsed_ms_=0;
    if(!valid_lab_ipv4(ip)) { out={"Enter a private LAN IPv4 address (RFC1918)."}; return false; }
    return start_endpoint(ip,22,pin,out);
}
#if defined(DEVOPS_SSH_TEST_LOOPBACK) && !defined(__SWITCH__)
bool SshProbe::start_test_loopback(unsigned short port,const std::string& pin,Lines& out) {
    if(active() || port==0) return false;
    outcome_="NOT STARTED"; last_elapsed_ms_=0;
    return start_endpoint("127.0.0.1",port,pin,out);
}
#endif
bool SshProbe::start_endpoint(const std::string& ip,unsigned short port,const std::string& pin,Lines& out) {
    if(!valid_sha256_pin(pin)) { out={"Enter the trusted SHA256: fingerprint (43 base64 chars)."}; return false; }
#ifndef DEVOPS_HAVE_SSH2
    (void)ip; (void)port; out=ssh_runtime(); return false;
#else
    if(libssh2_init(0)!=0) { out={"Unable to initialize libssh2."}; return false; }
    initialized_=true;
    session_=libssh2_session_init();
    if(!session_) { out={"Unable to allocate SSH session."}; reset(); return false; }
    libssh2_session_set_blocking(session_,0);
    // Only modern key exchange methods; fail closed if this port cannot provide one.
    if(libssh2_session_method_pref(session_,LIBSSH2_METHOD_KEX,"curve25519-sha256,curve25519-sha256@libssh.org,ecdh-sha2-nistp256,diffie-hellman-group14-sha256,diffie-hellman-group16-sha512")!=0 ||
       libssh2_session_method_pref(session_,LIBSSH2_METHOD_HOSTKEY,"ssh-ed25519,ecdsa-sha2-nistp256,ecdsa-sha2-nistp384,ecdsa-sha2-nistp521,rsa-sha2-512,rsa-sha2-256")!=0) {
        out={"No compatible modern SSH key algorithms in this build."}; reset(); return false;
    }
    fd_=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(fd_<0 || fd_>=FD_SETSIZE) { out={"Unable to allocate SSH socket."}; reset(); return false; }
    int flags=fcntl(fd_,F_GETFL,0);
    if(flags<0 || fcntl(fd_,F_SETFL,flags|O_NONBLOCK)<0) { out={"Unable to configure nonblocking socket."}; reset(); return false; }
    sockaddr_in address{}; address.sin_family=AF_INET; address.sin_port=htons(port);
    if(inet_pton(AF_INET,ip.c_str(),&address.sin_addr)!=1) { out={"Invalid address."}; reset(); return false; }
    int rc=connect(fd_,reinterpret_cast<sockaddr*>(&address),sizeof(address));
    if(rc<0 && errno!=EINPROGRESS && errno!=EWOULDBLOCK) { out={"TCP connection failed (errno "+std::to_string(errno)+")."}; reset(); return false; }
    state_=rc==0?2:1;
    expected_=pin; started_=std::chrono::steady_clock::now(); deadline_=started_+std::chrono::seconds(8); outcome_="IN PROGRESS";
    out={"SSH identity check started. No credentials sent."}; return true;
#endif
}
bool SshProbe::tick(Lines& out) {
#ifndef DEVOPS_HAVE_SSH2
    (void)out; return false;
#else
    if(!active()) return false;
    if(std::chrono::steady_clock::now()>=deadline_) { out={"SSH identity check timed out."}; finish("TIMEOUT",out); return true; }
    if(state_==1) {
        fd_set writes; FD_ZERO(&writes); FD_SET(fd_,&writes);
        timeval timeout{};
        int r=select(fd_+1,nullptr,&writes,nullptr,&timeout);
        if(r==0 || (r<0 && errno==EINTR)) return false;
        int e=0; socklen_t len=sizeof(e);
        if(r<0 || getsockopt(fd_,SOL_SOCKET,SO_ERROR,&e,&len)<0 || e!=0) { out={"SSH TCP connection failed."}; finish("TCP FAILED",out); return true; }
        state_=2;
    }
    int rc=libssh2_session_handshake(session_,fd_);
    if(rc==LIBSSH2_ERROR_EAGAIN) return false;
    if(rc!=0) { out={"SSH handshake failed ("+std::to_string(rc)+")."}; finish("HANDSHAKE FAILED",out); return true; }
    const auto* hash=reinterpret_cast<const unsigned char*>(libssh2_hostkey_hash(session_,LIBSSH2_HOSTKEY_HASH_SHA256));
    if(!hash) { out={"SHA256 host-key fingerprint unavailable. Connection closed."}; finish("UNVERIFIED",out); }
    else if(!fingerprint_matches(hash,expected_)) { out={"Host-key mismatch. Connection closed without authentication."}; finish("MISMATCH",out); }
    else {
        out={"Host key matched the trusted SHA256 fingerprint.","Identity verified against the supplied pin. No authentication attempted."};
        const char* kex=libssh2_session_methods(session_,LIBSSH2_METHOD_KEX);
        const char* key=libssh2_session_methods(session_,LIBSSH2_METHOD_HOSTKEY);
        if(kex) out.push_back(std::string("Key exchange: ")+kex);
        if(key) out.push_back(std::string("Host-key algorithm: ")+key);
        finish("VERIFIED",out);
    }
    return true;
#endif
}
bool SshProbe::cancel(Lines& out) {
    if(!active()) return false;
    out={"SSH identity check cancelled."}; finish("CANCELLED",out); return true;
}
}
