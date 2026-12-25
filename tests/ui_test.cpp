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
    assert(nav_at(30,123)==0 && nav_at(235,177)==0);
    assert(nav_at(30,178)==-1 && nav_at(30,189)==1);
    assert(nav_at(100,255)==2 && nav_at(100,321)==3);
    assert(nav_at(236,321)==-1 && nav_at(100,387)==-1);
    std::deque<Entry> log{{"A long line of terminal output",ink}};
    draw_terminal(c,0,"SOCKET READY",log,0,"PROFILE: "+std::string(32,'W'));
    ProfileStore profiles; Profile draft{"Example","AWS","Lab"};
    std::string notice; assert(profiles.upsert(0,draft,notice));
    draw_profiles(c,profiles,0,"Example","",false,draft,0,false);
    draw_profiles(c,profiles,0,"Example","",true,draft,1,false);
    draw_catalog(c,0,0);
    draw_ssh(c,"192.168.10.20","SHA256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",2,"HANDSHAKE FAILED",{"Fixture"},true,8000);
    std::cout<<"UI rendering and navigation checks passed\n";
}
