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
    check(s.upsert(0,{"Lab AWS","AWS","dev"},error));
    check(!s.upsert(1,{"Lab AWS","SSH","dev"},error));
    check(!s.upsert(1,{"bad\tname","SSH","dev"},error));
    check(!s.upsert(1,{"Other","invalid","dev"},error));
    check(!s.upsert(1,{"Other","SSH","invalid"},error));
    Profile cloud=s.items()[0];cloud.cloud_region="eu-west-1";check(s.upsert(0,cloud,error));
    Profile invalid=cloud;invalid.cloud_tenant="00000000-0000-0000-0000-000000000001";check(!s.upsert(0,invalid,error));
    check(s.save(path,error));
    ProfileStore loaded; check(loaded.load(path,error));
    check(loaded.items().size()==1 && loaded.items()[0].name=="Lab AWS" && loaded.items()[0].cloud_region=="eu-west-1");
    check(loaded.upsert(0,{"Lab OpenShift","OpenShift","dev"},error));
    check(loaded.save(path,error)); check(s.load(path,error));
    check(s.items()[0].service=="OpenShift");
    for(size_t i=1;i<ProfileStore::limit;++i) check(s.upsert(i,{"Lab "+std::to_string(i),"SSH","dev"},error));
    check(!s.upsert(ProfileStore::limit,{"Overflow","SSH","dev"},error));
    check(s.erase(0)); check(s.items().size()==15);
    check(!s.erase(99));
    ProfileStore filtered;
    check(filtered.upsert(0,{"Cloud","AWS","dev"},error));
    check(filtered.upsert(1,{"Cluster","OpenShift","dev"},error));
    check(filtered.upsert(2,{"Cloud 2","AWS","prod"},error));
    for(size_t i=3;i<7;++i) check(filtered.upsert(i,{"Cloud "+std::to_string(i),"AWS","dev"},error));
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
    check(filtered.add_environment("Integración QA",error));
    auto custom=filtered.environments().back().id;
    check(filtered.upsert(filtered.items().size(),{"Browser","Chromium NX2",custom,"tools.example.invalid",443},error));
    check(!filtered.erase_environment(3,error));
    check(filtered.update_environment(3,"QA nueva",0x58e6b0,true,error));
    check(filtered.items().back().environment==custom);
    browser.set_filter(0);browser.set_environment(filtered,custom);check(browser.visible(filtered).size()==1);
    check(filtered.save(path,error));ProfileStore restored;check(restored.load(path,error));
    check(restored.environment(custom)&&restored.environment(custom)->critical);
    check(restored.items().back().host=="tools.example.invalid");
    check(!restored.upsert(0,{"Bad","GitHub","dev","https://user:pass@example.invalid",443},error));
    check(restored.erase(restored.items().size()-1));check(restored.erase_environment(3,error));
    ProfileStore cloudstore;
    Profile az{"Azure demo","Azure","dev"};az.cloud_tenant="00000000-0000-0000-0000-000000000001";az.cloud_client="00000000-0000-0000-0000-000000000002";
    check(cloudstore.upsert(0,az,error)&&cloudstore.save(path,error));
    check(restored.load(path,error)&&restored.items()[0].cloud_tenant==az.cloud_tenant&&restored.items()[0].cloud_client==az.cloud_client);
    az.cloud_tenant="invalid";check(!cloudstore.upsert(0,az,error));
    // Use exact default colors for the V2 fixture.
    { std::ofstream out(path,std::ios::binary);out<<"DEVOPSNX2-PROFILES-2\n";for(const auto& e:default_environments())out<<"E\t"<<e.id<<"\t"<<e.name<<"\t"<<e.color<<"\t"<<e.critical<<"\n";out<<"P\tLegacy AWS\tAWS\tdev\t\t0\n"; }
    ProfileStore v2;check(v2.load(path,error)&&v2.items()[0].cloud_region.empty()&&v2.items()[0].name=="Legacy AWS");
    { std::ofstream out(path,std::ios::binary);out<<"DEVOPSNX2-PROFILES-1\nLegacy\tAWS\tStaging\n"; }
    ProfileStore migrated;check(migrated.load(path,error)&&migrated.items().at(0).environment=="pre");
    { std::ofstream out(path,std::ios::binary); out<<"DEVOPSNX2-PROFILES-1\n"<<"bad\0row\n"; }
    ProfileStore broken; check(!broken.load(path,error)); check(!broken.writable());
    check(!broken.save(path,error)); check(!broken.upsert(0,{"Valid","AWS","dev"},error));
    std::remove(path.c_str());
    std::cout<<"Profile validation, persistence, limits and corruption checks passed\n";
}
