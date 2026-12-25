#include "ssh_probe.hpp"
#include <cstdlib>
#include <iostream>
using namespace devops;
void check(bool yes) { if(!yes) std::exit(1); }
int main() {
    check(valid_lab_ipv4("192.168.10.5")); check(valid_lab_ipv4("10.0.0.1")); check(valid_lab_ipv4("172.31.255.1"));
    check(!valid_lab_ipv4("172.32.0.1")); check(!valid_lab_ipv4("8.8.8.8")); check(!valid_lab_ipv4("127.0.0.1"));
    check(!valid_lab_ipv4("192.168.1.01")); check(!valid_lab_ipv4("192.168.1.256")); check(!valid_lab_ipv4("10.0.0.1:22"));
    unsigned char hash[32]{}; auto pin=fingerprint_sha256(hash);
    check(pin=="SHA256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA");
    check(valid_sha256_pin(pin)); check(fingerprint_matches(hash,pin));
    hash[31]=255;
    check(fingerprint_sha256(hash)=="SHA256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAP8");
    check(!fingerprint_matches(hash,pin)); check(!valid_sha256_pin(pin+"="));
    check(!valid_sha256_pin("SHA256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAB"));
    check(!fingerprint_matches(nullptr,pin));
    SshProbe p; Lines output;
    check(!p.active()); check(p.outcome()=="NOT RUN"); check(p.elapsed_ms()==0); check(!p.tick(output)); check(!p.cancel(output));
    check(!p.start("8.8.8.8",pin,output)); check(!p.active()); check(p.outcome()=="NOT STARTED"); p.clear_result(); check(p.outcome()=="NOT RUN");
    check(!p.start("192.168.1.20","bad",output)); check(!p.active());
    check(!ssh_runtime().empty());
    std::cout<<"SSH offline validation and fingerprint checks passed (no network requests)\n";
}
