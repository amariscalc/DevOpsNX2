#include <switch.h>
#include <SDL2/SDL.h>
#include <curl/curl.h>
#include "core.hpp"
#include "diagnostics.hpp"
#include "font.hpp"
#include <algorithm>
#include <deque>
#include <cstdio>
#include <string>
#include <utility>

namespace {
constexpr int W=1280,H=720;
constexpr unsigned bg=0x0b111c, panel=0x141f30, ink=0xe0e8f4, muted=0x8e9db5, green=0x58e6b0;
SDL_Renderer* renderer=nullptr;
void color(unsigned c) { SDL_SetRenderDrawColor(renderer,c>>16,(c>>8)&255,c&255,255); }
void rect(int x,int y,int w,int h,unsigned c) { color(c); SDL_Rect r{x,y,w,h}; SDL_RenderFillRect(renderer,&r); }
void label(int x,int y,const std::string& str,unsigned c,int zoom=1,int max=110) {
    color(c);
    int n=0;
    for(unsigned char ch:str) {
        if(n++ >= max) break;
        if(ch<32 || ch>126) ch='?';
        for(int py=0;py<20;++py) for(int px=0;px<10;++px)
            if(glyphs[ch-32][py] & (1u<<px)) {
                SDL_Rect r{x+px*zoom,y+py*zoom,zoom,zoom}; SDL_RenderFillRect(renderer,&r);
            }
        x+=10*zoom;
    }
}
struct Entry { std::string text; unsigned color; };
std::deque<Entry> loglines;
int scroll=0;
void add(std::string text,unsigned c=ink) {
    for(char& ch:text) if(static_cast<unsigned char>(ch)<32 || static_cast<unsigned char>(ch)>126) ch='?';
    do {
        loglines.push_back({text.substr(0,91),c});
        if(text.size()<=91) break;
        text.erase(0,91);
    } while(true);
    while(loglines.size()>160) loglines.pop_front();
    scroll=0;
}
void draw(size_t selected,const std::string& status) {
    rect(0,0,W,H,bg);
    label(32,20,"DevOpsNX2",green,2);
    label(290,35,"v0.0.2 / native diagnostic terminal",muted);
    label(1000,35,"SWITCH 2",muted);
    rect(25,82,970,565,panel);
    rect(38,95,944,44,0x1d2c40);
    label(56,107,"LOCAL SESSION",ink);
    label(655,107,status,green,1,30);
    constexpr int visible=19;
    int end=std::max(0,int(loglines.size())-scroll);
    int start=std::max(0,end-visible);
    for(int i=start;i<end;++i) label(52,151+(i-start)*24,loglines[i].text,loglines[i].color,1,91);
    rect(38,611,944,24,0x0b111c);
    label(52,613,"nx2> "+devops::shortcuts[selected],green,1,90);
    rect(1008,82,247,565,panel);
    label(1028,102,"SERVICE MODULES",ink);
    int y=146;
    for(const auto& item: std::vector<std::pair<std::string,unsigned>>{{"SSH",green},{"AWS",0xffad52},{"AZURE",0x6ab4ff},{"OPENSHIFT",0xff7882}}) {
        rect(1022,y,219,83,0x1d2c40);
        rect(1022,y,4,83,item.second);
        label(1036,y+12,item.first,item.second);
        label(1036,y+40,"PLANNED",muted);
        y+=94;
    }
    label(1028,536,"NO CREDENTIALS",muted);
    label(1028,560,"DIAGNOSTIC MODE",muted);
    label(32,668,"A Run  X Keyboard  L/R Command  Up/Down Scroll  B Cancel TLS  Y Clear  + Exit",ink);
    SDL_RenderPresent(renderer);
}
bool keyboard(std::string& value) {
    SwkbdConfig kbd;
    Result rc=swkbdCreate(&kbd,0);
    if(R_FAILED(rc)) { add("Keyboard unavailable. Use L/R and A."); return false; }
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetStringLenMax(&kbd,200);
    swkbdConfigSetReturnButtonFlag(&kbd,0);
    swkbdConfigSetHeaderText(&kbd,"DevOpsNX2 command (no secrets)");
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
    PadState pad; padConfigureInput(1,HidNpadStyleSet_NpadStandard); padInitializeDefault(&pad);
    add("DevOpsNX2 0.0.2",green);
    add("Native Switch 2 terminal / diagnostic preview");
    add(network?"Socket service initialized.":"Socket service unavailable.");
    add(romfs?"ROMFS initialized.":"ROMFS unavailable; TLS will fail closed.");
    add("Type help or select a command with L/R.");
    size_t selected=0; bool running=true;
    devops::TlsProbe probe;
    auto run=[&](const std::string& cmd) {
        auto reply=devops::dispatch(cmd);
        // Do not echo arbitrary input; credentials accidentally entered are not retained.
        if(std::find(devops::shortcuts.begin(),devops::shortcuts.end(),cmd)!=devops::shortcuts.end()) add("nx2> "+cmd,green);
        else add("nx2> [command submitted]",green);
        if(reply.action==devops::Action::Clear) { loglines.clear(); scroll=0; }
        if(reply.action==devops::Action::Exit) running=false;
        if(reply.action==devops::Action::Network) reply.lines=network?devops::network_status():devops::Lines{"Socket initialization failed."};
        if(reply.action==devops::Action::Status) {
            reply.lines={network?"Socket initialization: OK":"Socket initialization: failed",
                         romfs?"ROMFS: OK":"ROMFS: unavailable"};
            if(curl_ok) { auto detail=devops::runtime_status(); reply.lines.insert(reply.lines.end(),detail.begin(),detail.end()); }
            else reply.lines.push_back("curl initialization: failed or unavailable");
        }
        if(reply.action==devops::Action::TLS || reply.action==devops::Action::TLSSync) {
            if(curl_ok && romfs) probe.start("romfs:/ca-bundle.pem",reply.lines,reply.action==devops::Action::TLSSync);
            else reply.lines={"TLS unavailable (socket, curl or ROMFS initialization failed)."};
        }
        for(const auto& line:reply.lines) add(line);
    };
    while(running && appletMainLoop()) {
        SDL_Event e; while(SDL_PollEvent(&e)) if(e.type==SDL_QUIT) running=false;
        padUpdate(&pad); auto buttons=padGetButtonsDown(&pad);
        if(buttons&HidNpadButton_Plus) break;
        if(buttons&HidNpadButton_L) selected=(selected+devops::shortcuts.size()-1)%devops::shortcuts.size();
        if(buttons&HidNpadButton_R) selected=(selected+1)%devops::shortcuts.size();
        if(buttons&HidNpadButton_Up) scroll=std::min(scroll+3,std::max(0,int(loglines.size())-19));
        if(buttons&HidNpadButton_Down) scroll=std::max(0,scroll-3);
        if(buttons&HidNpadButton_B) {
            devops::Lines lines; if(probe.cancel(lines)) for(const auto& line:lines) add(line,muted);
        }
        if(buttons&HidNpadButton_Y) run("clear");
        if(buttons&HidNpadButton_A) run(devops::shortcuts[selected]);
        if(running && (buttons&HidNpadButton_X)) {
            if(probe.active()) add("Cancel or finish HTTPS before opening the keyboard.",muted);
            else { std::string command; if(keyboard(command)) run(command); }
        }
        devops::Lines result;
        if(running && probe.tick(result)) for(const auto& line:result) add(line);
        if(running) draw(selected,probe.active()?probe.phase():(network?"SOCKET READY":"OFFLINE"));
        SDL_Delay(16);
    }
    devops::Lines discarded; probe.cancel(discarded);
    SDL_DestroyRenderer(renderer); SDL_DestroyWindow(window); SDL_Quit();
    if(curl_ok) curl_global_cleanup();
    if(romfs) romfsExit();
    if(network) socketExit();
    return 0;
}
