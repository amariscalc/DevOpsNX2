#include "ui.hpp"
#include "font.hpp"
#include "core.hpp"
#include "catalog.hpp"
#include <algorithm>
namespace devops {
void Canvas::rect(int x,int y,int w,int h,unsigned c) {
    int left=std::max(0,x), right=std::min(W,x+w), top=std::max(0,y), bottom=std::min(H,y+h);
    if(left>=right || top>=bottom) return;
    for(int py=top;py<bottom;++py) std::fill(pixels.begin()+py*W+left,pixels.begin()+py*W+right,0xff000000u|c);
}
void Canvas::label(int x,int y,const std::string& str,unsigned c,int zoom,int max) {
    int n=0;
    for(unsigned char ch:str) {
        if(n++>=max) break;
        if(ch<32||ch>126) ch='?';
        for(int py=0;py<20;++py) for(int px=0;px<10;++px)
            if(glyphs[ch-32][py]&(1u<<px)) rect(x+px*zoom,y+py*zoom,zoom,zoom,c);
        x+=10*zoom;
    }
}
static void header(Canvas& c,const std::string& section) {
    c.rect(0,0,W,H,bg); c.label(32,20,"DevOpsNX2",green,2);
    c.label(290,35,"v0.0.6 / "+section,muted); c.label(1000,35,"SWITCH 2",muted);
}
void draw_terminal(Canvas& c,size_t selected,const std::string& status,const std::deque<Entry>& log,int scroll,const std::string& context) {
    header(c,"native diagnostic terminal");
    c.rect(25,82,970,565,panel); c.rect(38,95,944,44,0x1d2c40);
    c.label(56,107,context.empty()?"LOCAL SESSION":context,ink,1,55);
    c.label(655,107,status,green,1,30);
    int end=std::max(0,int(log.size())-scroll), start=std::max(0,end-19);
    for(int i=start;i<end;++i) c.label(52,151+(i-start)*24,log[i].text,log[i].color,1,91);
    c.rect(38,611,944,24,bg); c.label(52,613,"nx2> "+shortcuts[selected],green,1,90);
    c.rect(1008,82,247,565,panel); c.label(1028,102,"SERVICE MODULES",ink);
    int y=146;
    for(const auto& item:std::vector<std::pair<std::string,unsigned>>{{"SSH",green},{"AWS",0xffad52},{"AZURE",0x6ab4ff},{"OPENSHIFT",0xff7882}}) {
        c.rect(1022,y,219,83,0x1d2c40); c.rect(1022,y,4,83,item.second);
        c.label(1036,y+12,item.first,item.second); c.label(1036,y+40,item.first=="SSH"?"LAB CHECK":"PLANNED",muted); y+=94;
    }
    c.label(1028,536,"NO CREDENTIALS",muted); c.label(1028,560,"DIAGNOSTIC MODE",muted);
    c.label(32,649,"A Run   X Keyboard   L/R Command   Up/Down Scroll   B Cancel TLS",ink);
    c.label(32,675,"- Profiles   ZL Catalog   Y Clear   + Exit",ink);
}
void draw_catalog(Canvas& c,size_t group,size_t selected) {
    header(c,"cloud command reference");
    const auto& groups=command_catalog();
    if(group>=groups.size()) return;
    const auto& g=groups[group];
    if(selected>=g.commands.size()) return;
    c.rect(25,82,1230,565,panel);
    c.label(48,103,"OFFLINE COMMAND CATALOG",ink);
    c.label(880,103,"REFERENCE ONLY",muted);
    for(size_t i=0;i<groups.size();++i) {
        int x=48+int(i)*295;
        c.rect(x,146,280,54,i==group?0x28455a:0x1d2c40);
        if(i==group)c.rect(x,146,4,54,green);
        c.label(x+15,162,groups[i].name,i==group?green:ink);
    }
    for(size_t i=0;i<g.commands.size();++i) {
        int y=224+int(i)*69;
        c.rect(48,y,545,60,i==selected?0x28455a:0x1d2c40);
        if(i==selected)c.rect(48,y,4,60,green);
        c.label(64,y+20,g.commands[i].command,ink,1,51);
    }
    const auto& r=g.commands[selected];
    c.rect(612,224,620,353,0x1d2c40);
    c.label(632,246,"PURPOSE",muted); c.label(632,274,r.purpose,ink,1,57);
    c.label(632,327,"REQUIRES",muted); c.label(632,355,r.requirement,ink,1,57);
    c.label(632,408,"ILLUSTRATIVE OUTPUT",muted); c.label(632,436,r.sample,green,1,57);
    c.label(632,505,"Not executed. No account data.",muted);
    c.label(48,608,"A shows this reference in the local terminal. No cloud API request is sent.",muted,1,116);
    c.label(32,663,"L/R Provider   Up/Down Command   A View in terminal   B Back   + Exit",ink);
}
void draw_ssh(Canvas& c,const std::string& ip,const std::string& pin,int field,const std::string& phase,const std::vector<std::string>& result,bool available,long elapsed_ms) {
    header(c,"SSH / lab server identity");
    c.rect(25,82,1230,565,panel);
    c.label(48,103,"VERIFY SSH SERVER IDENTITY",ink);
    c.label(820,103,available?"LIBSSH2 AVAILABLE":"LIBSSH2 UNAVAILABLE",available?green:muted);
    c.rect(48,145,1184,77,field==0?0x28455a:0x1d2c40);
    c.label(66,155,"AUTHORIZED PRIVATE LAN IPV4  /  PORT 22",muted);
    c.label(66,182,ip.empty()?"Enter IPv4 address":ip,ink);
    c.rect(48,238,1184,77,field==1?0x28455a:0x1d2c40);
    c.label(66,248,"TRUSTED SHA256 HOST-KEY FINGERPRINT",muted);
    c.label(66,275,pin.empty()?"Enter fingerprint from your server administrator":pin,ink,1,112);
    c.rect(48,331,1184,59,field==2?0x28455a:0x1d2c40);
    c.label(66,350,"VERIFY IDENTITY ONLY",green);
    const bool bad=phase=="MISMATCH"||phase=="TCP FAILED"||phase=="HANDSHAKE FAILED"||phase=="TIMEOUT"||phase=="UNVERIFIED";
    const unsigned state_color=bad?0xff7882:phase=="VERIFIED"?green:muted;
    c.label(650,350,phase+(elapsed_ms>0?" / "+std::to_string(elapsed_ms)+" ms":""),state_color,1,55);
    c.label(48,408,"Use an authorized lab server. Obtain its fingerprint through a trusted channel.",muted,1,116);
    c.label(48,432,"No password, private key, shell, or command execution. Nothing is saved.",muted,1,116);
    int y=478;
    for(const auto& line:result) { if(y>604)break; c.label(48,y,line,ink,1,116);y+=24; }
    c.label(32,663,"Up/Down Field   A Edit / Verify   B Cancel / Back   + Exit",ink);
}
void draw_profiles(Canvas& c,const ProfileStore& store,size_t selection,const std::string& active,const std::string& notice,bool editing,const Profile& draft,int field,bool deleting) {
    header(c,"connection profiles");
    c.rect(25,82,485,565,panel); c.rect(525,82,730,565,panel);
    c.label(48,103,"SAVED PROFILES",ink); c.label(550,103,editing?"EDIT PROFILE":"PROFILE DETAILS",ink);
    const auto& items=store.items();
    size_t top=selection>6?selection-6:0;
    for(size_t i=top;i<items.size() && i<top+7;++i) {
        int y=143+int(i-top)*67; c.rect(42,y,450,59,i==selection?0x28455a:0x1d2c40);
        if(i==selection)c.rect(42,y,4,59,green);
        c.label(56,y+8,items[i].name,ink,1,37); c.label(56,y+31,items[i].service+" / "+items[i].environment+(items[i].name==active?"  *":""),muted,1,42);
    }
    if(items.empty()) c.label(48,151,"No saved profiles. Press X to add.",muted);
    if(editing) {
        const std::vector<std::pair<std::string,std::string>> fields{{"NAME",draft.name.empty()?"Enter name":draft.name},{"SERVICE",draft.service},{"ENVIRONMENT",draft.environment}};
        for(int i=0;i<3;++i) {
            int y=150+i*94; c.rect(550,y,676,78,field==i?0x28455a:0x1d2c40);
            if(field==i)c.rect(550,y,4,78,green);
            c.label(568,y+8,fields[i].first,muted); c.label(568,y+35,fields[i].second,ink,1,60);
        }
        c.label(550,446,"Name is a local label. Do not enter credentials.",muted);
        c.label(550,476,"Service and environment are metadata only.",muted);
    } else if(selection<items.size()) {
        const auto& p=items[selection];
        c.label(550,155,p.name,green,2,32);
        c.label(550,223,"SERVICE       "+p.service,ink); c.label(550,261,"ENVIRONMENT   "+p.environment,ink);
        c.label(550,299,p.name==active?"ACTIVE CONTEXT (local only)":"NOT SELECTED",muted);
        c.label(550,365,"Connection not implemented in this preview.",muted);
        c.label(550,395,"A selects this context without network access.",muted);
    } else c.label(550,155,"Create a profile to group future connections.",muted);
    if(deleting) { c.rect(550,510,676,72,0x412c32); c.label(565,525,"Delete selected profile? A confirms / B cancels",0xffb5aa); }
    c.label(550,606,notice,green,1,65);
    c.label(32,650,editing?"Up/Down Field   A Edit name / cycle   L/R Change value   Y Save   B Cancel": "Up/Down Select   A Activate   X New   Y Edit   ZR Delete   B Back",ink);
    c.label(32,677,"+ Exit",muted);
}
}
