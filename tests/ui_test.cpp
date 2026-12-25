#include "ui.hpp"
#include <cassert>
#include <iostream>
using namespace devops;
int main() {
    Canvas c;
    assert(c.pixels.size()==size_t(W*H));
    c.rect(0,0,W,H,bg);
    c.rect(-2,-2,4,4,0xffffff);
    assert(c.pixels[0]==0xffffffff);
    assert(c.pixels[2]==(0xff000000u|bg));
    c.blend(0,0,0x000000,128);
    assert(c.pixels[0]==0xff7f7f7f);
    c.round_rect(10,10,40,40,8,0xffffff);
    assert(c.pixels[10*W+10]==(0xff000000u|bg));
    assert(c.pixels[30*W+30]==0xffffffff);
    assert(c.measure("WWWW",Font::Body)>c.measure("iiii",Font::Body));
    assert(c.measure("WWWW",Font::Mono)==c.measure("iiii",Font::Mono));
    assert(nav_at(30,116)==0 && nav_at(235,164)==0);
    assert(nav_at(30,165)==-1 && nav_at(30,173)==1);
    assert(nav_at(100,230)==2 && nav_at(100,287)==3);
    assert(nav_at(100,344)==4 && nav_at(100,393)==-1);
    assert(nav_at(236,344)==-1 && nav_at(100,401)==-1);
    assert(dashboard_at(268,302)==0 && dashboard_at(768,302)==1);
    assert(dashboard_at(268,466)==2 && dashboard_at(768,466)==3);
    assert(dashboard_at(756,302)==-1 && dashboard_at(268,452)==-1);
    assert(dashboard_at(1256,466)==-1 && dashboard_at(268,616)==-1);
    assert(dashboard_move(0,-1,-1)==0 && dashboard_move(0,1,0)==1);
    assert(dashboard_move(1,0,1)==3 && dashboard_move(3,-1,0)==2);
    assert(dashboard_move(2,0,-1)==0 && dashboard_move(3,1,1)==3);
    draw_dashboard(c,0,DashboardState{});
    draw_dashboard(c,3,DashboardState{true,true,true,16,false,std::string(32,'W'),"OpenShift","Production"});
    std::deque<Entry> log{{"A long line of terminal output",ink}};
    draw_terminal(c,0,"SOCKET READY",log,0,"PROFILE: "+std::string(32,'W'));
    ProfileStore profiles; Profile draft{"Example","AWS","Lab"};
    std::string notice; assert(profiles.upsert(0,draft,notice));
    assert(profile_filter_at(268,182)==0 && profile_filter_at(434,229)==1);
    assert(profile_filter_at(426,182)==-1 && profile_filter_at(1256,182)==-1);
    assert(profile_filter_at(1098,182)==5 && profile_filter_at(268,230)==-1);
    assert(profile_row_at(283,269)==0 && profile_row_at(772,337)==-1);
    assert(profile_row_at(283,347)==1 && profile_row_at(283,503)==3);
    assert(profile_row_at(773,269)==-1 && profile_row_at(283,581)==-1);
    ProfileBrowser browser;
    draw_profiles(c,profiles,browser,"Example","",false,draft,0,false);
    draw_profiles(c,profiles,browser,"Example","",true,draft,1,false);
    draw_profiles(c,profiles,browser,"Example","",false,draft,0,true);
    browser.set_filter(3);
    draw_profiles(c,profiles,browser,"Example","",false,draft,0,false);
    draw_catalog(c,0,0);
    draw_ssh(c,"192.168.10.20","SHA256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",2,"HANDSHAKE FAILED",{"Fixture"},true,8000);
    std::cout<<"UI rendering and navigation checks passed\n";
}
