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
    assert(nav_at(30,110)==0 && nav_at(235,152)==0);
    assert(nav_at(30,153)==-1 && nav_at(30,159)==1);
    assert(nav_at(100,208)==2 && nav_at(100,257)==3);
    assert(nav_at(100,306)==4 && nav_at(100,355)==5);
    assert(nav_at(236,355)==-1 && nav_at(100,404)==-1);
    assert(dashboard_at(268,302)==0 && dashboard_at(1255,371)==0);
    assert(dashboard_at(268,384)==1 && dashboard_at(768,384)==2);
    assert(dashboard_at(268,506)==3 && dashboard_at(768,506)==4);
    assert(dashboard_at(756,384)==-1 && dashboard_at(268,372)==-1);
    assert(dashboard_at(1256,506)==-1 && dashboard_at(268,616)==-1);
    assert(dashboard_move(0,-1,-1)==0 && dashboard_move(0,0,1)==1);
    assert(dashboard_move(1,1,0)==2 && dashboard_move(2,0,1)==4);
    assert(dashboard_move(3,0,-1)==1 && dashboard_move(1,0,-1)==0);
    assert(dashboard_move(4,1,1)==4);
    draw_diagnostics(c,true,true,"Not checked",DiagnosticSnapshot{});
    DiagnosticSnapshot diag; diag.state=CheckState::Complete;diag.dns_ms=20;diag.tcp_ms=50;diag.tls_ms=110;diag.total_ms=160;diag.http_status=200;diag.curl_code=0;
    draw_diagnostics(c,true,true,"Local IPv4: 192.0.2.10",diag);
    diag.state=CheckState::Failed;diag.message="Example failure";diag.http_status=0;diag.tls_ms=-1;
    draw_diagnostics(c,true,true,"Not checked",diag);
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
