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
        check(!p.active());
        check(!p.tick(output));
        check(!p.cancel(output));
        check(!p.start(nullptr,output));
        check(!output.empty() && !p.active());
        auto* file=std::fopen(argv[1],"wb"); check(file!=nullptr); std::fclose(file);
        check(!p.start(argv[1],output));
        check(output[0].find("empty")!=std::string::npos);
        file=std::fopen(argv[1],"wb"); check(file!=nullptr); std::fputs("test data only",file); std::fclose(file);
        // No real connection: initialize handles, then cancel before the first tick.
        auto* info=curl_version_info(CURLVERSION_NOW);
        if(info && (info->features&CURL_VERSION_SSL) && (info->features&CURL_VERSION_ASYNCHDNS)) {
            check(p.start(argv[1],output));
            check(p.active());
            check(!p.start(argv[1],output));
            check(p.active());
            check(p.cancel(output));
            check(!p.active() && output[0].find("cancelled")!=std::string::npos);
            check(p.start(argv[1],output)); check(p.cancel(output));
        } else {
            check(!p.start(argv[1],output)); check(!p.active());
        }
        check(!runtime_status().empty());
        std::remove(argv[1]);
    }
    curl_global_cleanup();
    std::cout<<"Diagnostic lifecycle checks passed (no network requests)\n";
}
