#include "ssh_probe.hpp"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>
using namespace devops;
int main(int argc,char** argv) {
    if(argc!=4) return 2;
    const auto port=std::strtoul(argv[1],nullptr,10);
    if(port==0||port>65535) return 2;
    const std::string mode=argv[3];
    SshProbe probe; Lines lines;
    if(mode!="VERIFIED"&&mode!="MISMATCH"&&mode!="CANCELLED"&&mode!="TIMEOUT"&&mode!="TCP FAILED") return 2;
    if(!probe.start_test_loopback(static_cast<unsigned short>(port),argv[2],lines)) {
        for(const auto& l:lines) std::cerr<<l<<"\n";
        return 1;
    }
    if(mode=="CANCELLED") probe.cancel(lines);
    else {
        const auto limit=std::chrono::steady_clock::now()+std::chrono::seconds(10);
        while(probe.active()&&std::chrono::steady_clock::now()<limit) {
            probe.tick(lines); std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }
    for(const auto& l:lines) std::cout<<l<<"\n";
    std::cout<<"Result: "<<probe.outcome()<<"\n";
    return !probe.active()&&probe.outcome()==mode?0:1;
}
