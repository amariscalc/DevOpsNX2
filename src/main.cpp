#include <switch.h>
#include <SDL2/SDL.h>
#include <curl/curl.h>
#include "core.hpp"
#include "catalog.hpp"
#include "diagnostics.hpp"
#include "ui.hpp"
#include "profiles.hpp"
#include "ssh_probe.hpp"
#include <algorithm>
#include <deque>
#include <cstdio>
#include <string>
#include <utility>

namespace {
using namespace devops;
SDL_Renderer* renderer=nullptr;
SDL_Texture* texture=nullptr;
Canvas canvas;
std::deque<Entry> loglines;
int scroll=0;
void present() {
    SDL_UpdateTexture(texture,nullptr,canvas.pixels.data(),W*sizeof(uint32_t));
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer,texture,nullptr,nullptr);
    SDL_RenderPresent(renderer);
}
void add(std::string text,unsigned c=ink) {
    for(char& ch:text) if(static_cast<unsigned char>(ch)<32 || static_cast<unsigned char>(ch)>126) ch='?';
    do {
        loglines.push_back({text.substr(0,terminal_columns),c});
        if(text.size()<=terminal_columns) break;
        text.erase(0,terminal_columns);
    } while(true);
    while(loglines.size()>160) loglines.pop_front();
    scroll=0;
}
bool keyboard(std::string& value,const char* heading="DevOpsNX2 command (no secrets)",int maximum=200) {
    SwkbdConfig kbd;
    Result rc=swkbdCreate(&kbd,0);
    if(R_FAILED(rc)) { add("Keyboard unavailable. Use L/R and A."); return false; }
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetStringLenMax(&kbd,maximum);
    swkbdConfigSetReturnButtonFlag(&kbd,0);
    swkbdConfigSetHeaderText(&kbd,heading);
    char buffer[801]{};
    rc=swkbdShow(&kbd,buffer,sizeof(buffer));
    swkbdClose(&kbd);
    if(R_FAILED(rc)) { add("Keyboard closed or unavailable."); return false; }
    value=buffer;
    return true;
}
}
int main() {
    Result sockets=socketInitializeDefault();
    bool network=R_SUCCEEDED(sockets);
    bool romfs=R_SUCCEEDED(romfsInit());
    bool curl_ok=network && curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK;
    if(SDL_Init(SDL_INIT_VIDEO)<0) {
        consoleInit(nullptr);
        printf("DevOpsNX2: SDL initialization failed: %s\nPress + to exit.\n", SDL_GetError());
        PadState p; padConfigureInput(1,HidNpadStyleSet_NpadStandard); padInitializeDefault(&p);
        while(appletMainLoop()) { padUpdate(&p); if(padGetButtonsDown(&p)&HidNpadButton_Plus) break; consoleUpdate(nullptr); }
        consoleExit(nullptr); if(curl_ok) curl_global_cleanup(); if(romfs) romfsExit(); if(network) socketExit(); return 1;
    }
    SDL_Window* window=SDL_CreateWindow("DevOpsNX2",0,0,W,H,0);
    if(window) renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer && window) renderer=SDL_CreateRenderer(window,-1,0);
    if(!renderer) { if(window) SDL_DestroyWindow(window); SDL_Quit(); if(curl_ok) curl_global_cleanup(); if(romfs) romfsExit(); if(network) socketExit(); return 1; }
    SDL_RenderSetLogicalSize(renderer,W,H);
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,W,H);
    if(!texture) { SDL_DestroyRenderer(renderer); SDL_DestroyWindow(window); SDL_Quit(); if(curl_ok) curl_global_cleanup(); if(romfs) romfsExit(); if(network) socketExit(); return 1; }
    PadState pad; padConfigureInput(1,HidNpadStyleSet_NpadStandard); padInitializeDefault(&pad);
    add("DevOpsNX2 0.1.1",green);
    add("Native Switch 2 terminal / diagnostic preview");
    add(network?"Socket service initialized.":"Socket service unavailable.");
    add(romfs?"ROMFS initialized.":"ROMFS unavailable; TLS will fail closed.");
    add("Type help or select a command with L/R.");
    size_t selected=0; bool running=true;
    CommandPalette palette; bool palette_screen=false;
    bool dashboard_screen=true,return_home=false,diagnostics_screen=false;
    std::string local_ip="Not checked (Y to refresh)";
    int dashboard_selected=0;
    devops::TlsProbe probe;
    SshProbe ssh;
    bool ssh_screen=false;
    int ssh_field=0;
    std::string ssh_ip,ssh_pin;
    Lines ssh_result;
#ifdef DEVOPS_HAVE_SSH2
    const bool ssh_available=network;
#else
    const bool ssh_available=false;
#endif
    auto open_ssh=[&]() {
        if(probe.active()) { add("Cancel or finish HTTPS before opening SSH.",muted); return; }
        return_home=dashboard_screen; dashboard_screen=false;
        ssh.clear_result(); ssh_screen=true; ssh_field=0; ssh_result=ssh_runtime();
    };
    const std::string profile_path="sdmc:/switch/DevOpsNX2/profiles.tsv";
    ProfileStore profiles;
    std::string notice,active;
    profiles.load(profile_path,notice);
    if(!notice.empty()) add(notice,muted);
    bool profile_screen=false,editing=false,deleting=false,catalog_screen=false;
    size_t catalog_group=0,catalog_selected=0;
    auto open_catalog=[&]() {
        if(probe.active()) { add("Cancel or finish HTTPS before opening the catalog.",muted); return; }
        return_home=dashboard_screen; dashboard_screen=false;
        catalog_screen=true; catalog_selected=0;
        for(const auto& p:profiles.items()) if(p.name==active)
            for(size_t i=0;i<command_catalog().size();++i) if(command_catalog()[i].name==p.service) catalog_group=i;
    };
    ProfileBrowser profile_browser;
    size_t edit_index=0,delete_index=0;
    int field=0;
    Profile draft;
    auto save_profiles=[&](const ProfileStore& next) {
        if(!next.save(profile_path,notice)) return false;
        profiles=next; notice="Saved locally."; return true;
    };
    auto open_profiles=[&]() {
        if(probe.active()) { add("Cancel or finish HTTPS before opening profiles.",muted); return; }
        return_home=dashboard_screen; dashboard_screen=false;
        profile_screen=true; editing=false; deleting=false; profile_browser.clamp(profiles);
    };
    auto cycle=[&](int direction) {
        if(field==0) return;
        const auto& values=field==1?services:environments;
        auto& current=field==1?draft.service:draft.environment;
        auto it=std::find(values.begin(),values.end(),current);
        size_t index=it==values.end()?0:size_t(it-values.begin());
        current=values[(index+values.size()+(direction>0?1:values.size()-1))%values.size()];
    };
    auto open_diagnostics=[&]() {
        return_home=dashboard_screen; dashboard_screen=false; diagnostics_screen=true;
    };
    auto start_tls=[&](Lines& lines,bool sync) {
        if(curl_ok&&romfs) probe.start("romfs:/ca-bundle.pem",lines,sync);
        else { probe.unavailable("Socket, curl or ROMFS initialization failed."); lines={probe.snapshot().message}; }
    };
    auto run=[&](const std::string& cmd) {
        auto reply=devops::dispatch(cmd);
        // Only canonical allowlisted commands may enter the terminal echo or history.
        const auto canonical=canonical_command(cmd);
        if(!canonical.empty()) { add("nx2> "+canonical,green); palette.remember(canonical); }
        else add("nx2> [command submitted]",green);
        if(reply.action==devops::Action::Clear) { loglines.clear(); scroll=0; }
        if(reply.action==devops::Action::Exit) running=false;
        if(reply.action==devops::Action::Diagnostics) open_diagnostics();
        if(reply.action==devops::Action::Profiles) open_profiles();
        if(reply.action==devops::Action::Catalog) open_catalog();
        if(reply.action==devops::Action::SSHCheck) open_ssh();
        if(reply.action==devops::Action::SSHStatus) reply.lines=ssh_runtime();
        if(reply.action==devops::Action::Network) reply.lines=network?devops::network_status():devops::Lines{"Socket initialization failed."};
        if(reply.action==devops::Action::Status) {
            reply.lines={network?"Socket initialization: OK":"Socket initialization: failed",
                         romfs?"ROMFS: OK":"ROMFS: unavailable"};
            if(curl_ok) { auto detail=devops::runtime_status(); reply.lines.insert(reply.lines.end(),detail.begin(),detail.end()); }
            else reply.lines.push_back("curl initialization: failed or unavailable");
        }
        if(reply.action==devops::Action::TLS || reply.action==devops::Action::TLSSync) {
            start_tls(reply.lines,reply.action==devops::Action::TLSSync);
        }
        for(const auto& line:reply.lines) add(line);
    };
    auto draw_base=[&]() {
        if(dashboard_screen) {
            DashboardState state;
            state.socket_ready=network; state.https_ready=curl_ok&&romfs;
            state.ssh_ready=ssh_available; state.profiles=profiles.items().size();
            state.profile_writable=profiles.writable();
            for(const auto& p:profiles.items()) if(p.name==active) {
                state.active_profile=p.name; state.service=p.service; state.environment=p.environment;
            }
            draw_dashboard(canvas,dashboard_selected,state);
        } else draw_terminal(canvas,selected,probe.active()?probe.phase():(network?"SOCKET READY":"OFFLINE"),loglines,scroll,active.empty()?"":"PROFILE: "+active);
    };
    auto open_tool=[&](int tool) {
        if(tool==0) open_diagnostics();
        else if(tool==1) dashboard_screen=false;
        else if(tool==2) open_profiles();
        else if(tool==3) open_catalog();
        else if(tool==4) open_ssh();
    };
    while(running && appletMainLoop()) {
        int touch_nav=-1,touch_card=-1,touch_filter=-1,touch_row=-1;
        SDL_Event e;
        while(SDL_PollEvent(&e)) {
            if(e.type==SDL_QUIT) running=false;
            if(e.type==SDL_FINGERDOWN) {
                int x=int(e.tfinger.x*W),y=int(e.tfinger.y*H);
                touch_nav=nav_at(x,y);
                touch_card=dashboard_screen?dashboard_at(x,y):-1;
                touch_filter=profile_screen&&!editing&&!deleting?profile_filter_at(x,y):-1;
                touch_row=profile_screen&&!editing&&!deleting?profile_row_at(x,y):-1;
            }
        }
        padUpdate(&pad); auto buttons=padGetButtonsDown(&pad);
        if(buttons&HidNpadButton_Plus) break;
        if(!running) break;
        const int current=dashboard_screen?0:diagnostics_screen?1:profile_screen?3:catalog_screen?4:ssh_screen?5:2;
        if(touch_nav>=0 && touch_nav!=current && !editing && !deleting && !probe.active() && !ssh.active()) {
            if(ssh_screen) { ssh_ip.clear(); ssh_pin.clear(); ssh_result.clear(); ssh.clear_result(); }
            profile_screen=catalog_screen=ssh_screen=diagnostics_screen=palette_screen=false;
            if(touch_nav==0) dashboard_screen=true;
            else open_tool(touch_nav-1);
            buttons=0; // A simultaneous controller input must not act in the new screen.
        }
        if(dashboard_screen) {
            int dx=(buttons&HidNpadButton_Right?1:0)-(buttons&HidNpadButton_Left?1:0);
            int dy=(buttons&HidNpadButton_Down?1:0)-(buttons&HidNpadButton_Up?1:0);
            dashboard_selected=dashboard_move(dashboard_selected,dx,dy);
            if(touch_card>=0) { dashboard_selected=touch_card; open_tool(dashboard_selected); }
            else if(buttons&HidNpadButton_A) open_tool(dashboard_selected);
            if(dashboard_screen) { draw_base(); present(); }
            SDL_Delay(16); continue;
        }
        if(diagnostics_screen) {
            Lines lines;
            if(buttons&HidNpadButton_B) {
                if(!probe.cancel(lines)) { diagnostics_screen=false; dashboard_screen=return_home; }
            } else if(!probe.active()) {
                if(buttons&HidNpadButton_Y) {
                    const auto network_lines=network?network_status():Lines{"Socket service unavailable."};
                    local_ip=network_lines.empty()?"Local IPv4 unavailable":network_lines.front();
                    for(const auto& line:network_lines) add(line);
                } else if(buttons&HidNpadButton_A) start_tls(lines,false);
            }
            for(const auto& line:lines) add(line);
            Lines result;
            if(probe.tick(result)) for(const auto& line:result) add(line);
            if(diagnostics_screen) draw_diagnostics(canvas,network,curl_ok&&romfs,local_ip,probe.snapshot());
            else draw_base();
            present(); SDL_Delay(16); continue;
        }
        if(catalog_screen) {
            const auto& groups=command_catalog();
            if(buttons&HidNpadButton_B) { catalog_screen=false; dashboard_screen=return_home; }
            else {
                if(buttons&HidNpadButton_L) { catalog_group=(catalog_group+groups.size()-1)%groups.size(); catalog_selected=0; }
                if(buttons&HidNpadButton_R) { catalog_group=(catalog_group+1)%groups.size(); catalog_selected=0; }
                const auto& refs=groups[catalog_group].commands;
                if(buttons&HidNpadButton_Up) catalog_selected=(catalog_selected+refs.size()-1)%refs.size();
                if(buttons&HidNpadButton_Down) catalog_selected=(catalog_selected+1)%refs.size();
                if(buttons&HidNpadButton_A) {
                    palette.remember(refs[catalog_selected].command);
                    for(const auto& line:reference_lines(refs[catalog_selected])) add(line);
                    catalog_screen=false; dashboard_screen=false; // Reference output belongs in the terminal.
                }
            }
            if(catalog_screen) draw_catalog(canvas,catalog_group,catalog_selected);
            else draw_base();
            present(); SDL_Delay(16); continue;
        }
        if(ssh_screen) {
            if(buttons&HidNpadButton_B) {
                if(!ssh.cancel(ssh_result)) { ssh_screen=false; dashboard_screen=return_home; ssh_ip.clear(); ssh_pin.clear(); ssh_result.clear(); ssh.clear_result(); }
            } else if(!ssh.active()) {
                if(buttons&HidNpadButton_Up) ssh_field=(ssh_field+2)%3;
                if(buttons&HidNpadButton_Down) ssh_field=(ssh_field+1)%3;
                if(buttons&HidNpadButton_A) {
                    if(ssh_field==0) { std::string v; if(keyboard(v,"Authorized lab IPv4",15)) { ssh_ip=v; ssh.clear_result(); ssh_result={"Address edited. Verify identity again."}; } }
                    else if(ssh_field==1) { std::string v; if(keyboard(v,"Trusted SHA256 fingerprint",50)) { ssh_pin=v; ssh.clear_result(); ssh_result={"Fingerprint edited. Verify identity again."}; } }
                    else if(ssh_available) ssh.start(ssh_ip,ssh_pin,ssh_result);
                    else ssh_result={"SSH backend or socket service unavailable."};
                }
            }
            if(ssh_screen) { ssh.tick(ssh_result); draw_ssh(canvas,ssh_ip,ssh_pin,ssh_field,ssh.active()?ssh.phase():ssh.outcome(),ssh_result,ssh_available,ssh.elapsed_ms()); }
            else draw_base();
            present(); SDL_Delay(16); continue;
        }
        if(profile_screen) {
            if(editing) {
                if(buttons&HidNpadButton_B) { editing=false; notice="Edit cancelled."; }
                else if(buttons&HidNpadButton_Y) {
                    auto next=profiles;
                    if(next.upsert(edit_index,draft,notice)) {
                        const auto old=edit_index<profiles.items().size()?profiles.items()[edit_index].name:std::string{};
                        if(save_profiles(next)) { if(!old.empty()&&active==old) active=draft.name; profile_browser.select_index(profiles,edit_index); editing=false; }
                    }
                } else {
                    if(buttons&HidNpadButton_Up) field=(field+2)%3;
                    if(buttons&HidNpadButton_Down) field=(field+1)%3;
                    if(buttons&HidNpadButton_L) cycle(-1);
                    if(buttons&HidNpadButton_R) cycle(1);
                    if(buttons&HidNpadButton_A) {
                        if(field==0) { std::string name; if(keyboard(name,"Profile label (no secrets)",32)) draft.name=name; }
                        else cycle(1);
                    }
                }
            } else if(deleting) {
                if(buttons&HidNpadButton_B) { deleting=false; notice="Delete cancelled."; }
                else if(buttons&HidNpadButton_A) {
                    auto next=profiles;
                    if(delete_index<profiles.items().size()) {
                        const auto old=profiles.items()[delete_index].name;
                        if(next.erase(delete_index)&&save_profiles(next)) {
                            if(active==old) active.clear();
                            profile_browser.clamp(profiles);
                        }
                    }
                    deleting=false;
                }
            } else if(buttons&HidNpadButton_B || buttons&HidNpadButton_Minus) { profile_screen=false; dashboard_screen=return_home; }
            else {
                const auto count=profiles.items().size();
                if(touch_filter>=0) { profile_browser.set_filter(size_t(touch_filter)); buttons=0; }
                else if(touch_row>=0) { profile_browser.select_row(profiles,profile_browser.page_start()+size_t(touch_row)); buttons=0; }
                if(buttons&HidNpadButton_L) profile_browser.cycle_filter(-1);
                if(buttons&HidNpadButton_R) profile_browser.cycle_filter(1);
                if(buttons&HidNpadButton_Up) profile_browser.move(profiles,-1);
                if(buttons&HidNpadButton_Down) profile_browser.move(profiles,1);
                const auto profile_selected=profile_browser.selected(profiles);
                if(buttons&HidNpadButton_X) {
                    if(!profiles.writable()) notice="Profile file is read-only.";
                    else if(count>=ProfileStore::limit) notice="Profile limit reached.";
                    else { edit_index=count; draft={"",services[profile_browser.filter()?profile_browser.filter()-1:0],environments[0]}; field=0; editing=true; notice.clear(); }
                } else if(profile_selected && (buttons&HidNpadButton_Y)) {
                    if(profiles.writable()) { edit_index=*profile_selected; draft=profiles.items()[*profile_selected]; field=0; editing=true; notice.clear(); }
                    else notice="Profile file is read-only.";
                } else if(profile_selected && (buttons&HidNpadButton_ZR)) {
                    if(profiles.writable()) {delete_index=*profile_selected; deleting=true; notice.clear();} else notice="Profile file is read-only.";
                } else if(profile_selected && (buttons&HidNpadButton_A)) {
                    active=profiles.items()[*profile_selected].name; notice="Selected locally. No connection established.";
                    add("Profile context selected (local only).",green); profile_screen=false; dashboard_screen=return_home;
                }
            }
            if(profile_screen) draw_profiles(canvas,profiles,profile_browser,active,notice,editing,draft,field,deleting);
            else draw_base();
            present(); SDL_Delay(16); continue;
        }
        if(palette_screen) {
            if(buttons&HidNpadButton_B) { palette_screen=false; }
            else if(buttons&HidNpadButton_X) {
                std::string query;
                if(keyboard(query,"Search public commands (no secrets)",200)) palette.search(query);
            } else if((buttons&HidNpadButton_Y)&&palette.group()==7&&!palette.searching()) {
                palette.clear_history();
            } else {
                if(buttons&HidNpadButton_L) palette.cycle(-1);
                if(buttons&HidNpadButton_R) palette.cycle(1);
                if(buttons&HidNpadButton_Up) palette.move(-1);
                if(buttons&HidNpadButton_Down) palette.move(1);
                if(buttons&HidNpadButton_A) {
                    const auto cmd=palette.selected();
                    if(!cmd.empty()) { palette_screen=false; run(cmd); }
                }
            }
            if(palette_screen) {draw_command_palette(canvas,palette);present();}
            SDL_Delay(16); continue;
        }
        if(!probe.active()&&(buttons&(HidNpadButton_Left|HidNpadButton_Right))) {
            palette.open((buttons&HidNpadButton_Left)?7:0);palette_screen=true;
            draw_command_palette(canvas,palette);present();SDL_Delay(16);continue;
        }
        if(buttons&HidNpadButton_ZR) { open_ssh(); if(ssh_screen) { draw_ssh(canvas,ssh_ip,ssh_pin,ssh_field,ssh.active()?ssh.phase():ssh.outcome(),ssh_result,ssh_available,ssh.elapsed_ms()); present(); SDL_Delay(16); continue; } }
        if(buttons&HidNpadButton_ZL) { open_catalog(); if(catalog_screen) { draw_catalog(canvas,catalog_group,catalog_selected); present(); SDL_Delay(16); continue; } }
        if(buttons&HidNpadButton_Minus) { open_profiles(); if(profile_screen) { draw_profiles(canvas,profiles,profile_browser,active,notice,editing,draft,field,deleting); present(); SDL_Delay(16); continue; } }
        if(buttons&HidNpadButton_L) selected=(selected+devops::shortcuts.size()-1)%devops::shortcuts.size();
        if(buttons&HidNpadButton_R) selected=(selected+1)%devops::shortcuts.size();
        if(buttons&HidNpadButton_Up) scroll=std::min(scroll+3,std::max(0,int(loglines.size())-terminal_visible));
        if(buttons&HidNpadButton_Down) scroll=std::max(0,scroll-3);
        if(buttons&HidNpadButton_B) {
            devops::Lines lines;
            if(probe.cancel(lines)) for(const auto& line:lines) add(line,muted);
            else { dashboard_screen=true; draw_base(); present(); SDL_Delay(16); continue; }
        }
        if(buttons&HidNpadButton_Y) run("clear");
        if(buttons&HidNpadButton_A) run(devops::shortcuts[selected]);
        if(running && !ssh_screen && !profile_screen && !catalog_screen && !diagnostics_screen && (buttons&HidNpadButton_X)) {
            if(probe.active()) add("Cancel or finish HTTPS before opening the keyboard.",muted);
            else {
                std::string command;
                if(keyboard(command)) {
                    const auto canonical=canonical_command(command);
                    if(!canonical.empty()) run(canonical);
                    else {
                        palette.search(command);
                        if(!palette.entries().empty()) palette_screen=true;
                        else run(command);
                    }
                }
            }
        }
        devops::Lines result;
        if(running && probe.tick(result)) for(const auto& line:result) add(line);
        if(running) {
            if(diagnostics_screen) draw_diagnostics(canvas,network,curl_ok&&romfs,local_ip,probe.snapshot());
            else if(catalog_screen) draw_catalog(canvas,catalog_group,catalog_selected);
            else if(ssh_screen) draw_ssh(canvas,ssh_ip,ssh_pin,ssh_field,ssh.active()?ssh.phase():ssh.outcome(),ssh_result,ssh_available,ssh.elapsed_ms());
            else if(profile_screen) draw_profiles(canvas,profiles,profile_browser,active,notice,editing,draft,field,deleting);
            else if(palette_screen) draw_command_palette(canvas,palette);
            else draw_base();
            present();
        }
        SDL_Delay(16);
    }
    devops::Lines discarded; probe.cancel(discarded); ssh.cancel(discarded);
    SDL_DestroyTexture(texture); SDL_DestroyRenderer(renderer); SDL_DestroyWindow(window); SDL_Quit();
    if(curl_ok) curl_global_cleanup();
    if(romfs) romfsExit();
    if(network) socketExit();
    return 0;
}
