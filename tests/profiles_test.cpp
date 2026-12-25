#include "profiles.hpp"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
using namespace devops;
void check(bool yes) { if(!yes) std::exit(1); }
int main(int argc,char** argv) {
    check(argc==2); std::string path=argv[1],error; ProfileStore s;
    check(s.load(path,error) && s.items().empty());
    check(s.upsert(0,{"Lab AWS","AWS","Lab"},error));
    check(!s.upsert(1,{"Lab AWS","SSH","Test"},error));
    check(!s.upsert(1,{"bad\tname","SSH","Test"},error));
    check(!s.upsert(1,{"Other","invalid","Test"},error));
    check(!s.upsert(1,{"Other","SSH","invalid"},error));
    check(s.save(path,error));
    ProfileStore loaded; check(loaded.load(path,error));
    check(loaded.items().size()==1 && loaded.items()[0].name=="Lab AWS");
    check(loaded.upsert(0,{"Lab OpenShift","OpenShift","Development"},error));
    check(loaded.save(path,error)); check(s.load(path,error));
    check(s.items()[0].service=="OpenShift");
    for(size_t i=1;i<ProfileStore::limit;++i) check(s.upsert(i,{"Lab "+std::to_string(i),"SSH","Test"},error));
    check(!s.upsert(ProfileStore::limit,{"Overflow","SSH","Test"},error));
    check(s.erase(0)); check(s.items().size()==15);
    check(!s.erase(99));
    ProfileStore filtered;
    check(filtered.upsert(0,{"Cloud","AWS","Lab"},error));
    check(filtered.upsert(1,{"Cluster","OpenShift","Test"},error));
    check(filtered.upsert(2,{"Cloud 2","AWS","Production"},error));
    for(size_t i=3;i<7;++i) check(filtered.upsert(i,{"Cloud "+std::to_string(i),"AWS","Test"},error));
    ProfileBrowser browser;
    check(browser.selected(filtered)==0);
    browser.set_filter(2);
    check(browser.visible(filtered)==std::vector<size_t>({0,2,3,4,5,6}));
    browser.move(filtered,-1); check(browser.selected(filtered)==6 && browser.page_start()==4);
    browser.move(filtered,1); check(browser.selected(filtered)==0 && browser.page_start()==0);
    browser.select_row(filtered,1); check(browser.selected(filtered)==2);
    browser.set_filter(3); check(!browser.selected(filtered)); browser.move(filtered,1); check(!browser.selected(filtered));
    browser.cycle_filter(1); check(browser.selected(filtered)==1);
    browser.select_index(filtered,2); check(browser.filter()==0 && browser.selected(filtered)==2);
    browser.set_filter(2); browser.select_index(filtered,6);
    check(filtered.erase(6)); browser.clamp(filtered); check(browser.selected(filtered)==5);
    browser.set_filter(99); check(browser.filter()==2);
    { std::ofstream out(path,std::ios::binary); out<<"DEVOPSNX2-PROFILES-1\n"<<"bad\0row\n"; }
    ProfileStore broken; check(!broken.load(path,error)); check(!broken.writable());
    check(!broken.save(path,error)); check(!broken.upsert(0,{"Valid","AWS","Lab"},error));
    std::remove(path.c_str());
    std::cout<<"Profile validation, persistence, limits and corruption checks passed\n";
}
