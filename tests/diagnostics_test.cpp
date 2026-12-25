#include "diagnostics.hpp"
#include <cstdio>
#include <cstdlib>
#include <iostream>
using namespace devops;
void check(bool yes) { if(!yes) std::exit(1); }
int main(int argc,char** argv) {
    check(argc==2);
    check(curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK);
    {
        TlsProbe p; Lines output;
        check(!p.active() && p.snapshot().state==CheckState::Idle);
        check(!p.tick(output));
        check(!p.cancel(output));
        check(!p.start(nullptr,output));
        check(!output.empty() && !p.active() && p.snapshot().state==CheckState::Unavailable);
        check(p.snapshot().dns_ms==-1 && p.snapshot().http_status==0);
        auto* file=std::fopen(argv[1],"wb"); check(file!=nullptr); std::fclose(file);
        check(!p.start(argv[1],output));
        check(output[0].find("empty")!=std::string::npos);
        file=std::fopen(argv[1],"wb"); check(file!=nullptr); std::fputs("test data only",file); std::fclose(file);
        // No real connection: initialize handles, then cancel before the first tick.
        auto* info=curl_version_info(CURLVERSION_NOW);
        if(info && (info->features&CURL_VERSION_SSL) && (info->features&CURL_VERSION_ASYNCHDNS)) {
            check(p.start(argv[1],output));
            check(p.active() && p.snapshot().state==CheckState::Running);
            check(!p.start(argv[1],output));
            check(p.active() && p.snapshot().state==CheckState::Running);
            check(p.cancel(output));
            check(!p.active() && output[0].find("cancelled")!=std::string::npos);
            check(p.snapshot().state==CheckState::Cancelled && p.snapshot().http_status==0);
            check(p.start(argv[1],output)); check(p.snapshot().state==CheckState::Running && p.snapshot().curl_code==-1); check(p.cancel(output));
        } else {
            check(!p.start(argv[1],output)); check(!p.active());
        }
        CloudConnection cfg;cfg.profile="Demo";cfg.region="eu-west-1";
        check(!p.start_cloud(cfg,CloudEndpoint::Identity,nullptr,output));
        check(p.snapshot().state==CheckState::Unavailable);
        if(info&&(info->features&CURL_VERSION_SSL)&&(info->features&CURL_VERSION_ASYNCHDNS)){
            check(p.start_cloud(cfg,CloudEndpoint::Identity,argv[1],output));
            check(output[0].find("oidc.eu-west-1.amazonaws.com")!=std::string::npos);
            check(p.cancel(output)); // never tick, no network
        }
        cfg.region="bad.example";check(!p.start_cloud(cfg,CloudEndpoint::ControlPlane,argv[1],output));
        check(!p.active());p.clear_result();check(p.snapshot().state==CheckState::Idle);
        p.unavailable("Fixture unavailable");
        check(p.snapshot().state==CheckState::Unavailable && p.snapshot().message=="Fixture unavailable");
        check(!runtime_status().empty());
        std::remove(argv[1]);
    }
    curl_global_cleanup();
    std::cout<<"Diagnostic lifecycle checks passed (no network requests)\n";
}
