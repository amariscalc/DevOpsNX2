#include "ui.hpp"
#include "font_atlas.hpp"
#include "core.hpp"
#include "catalog.hpp"
#include "integrations.hpp"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>
namespace devops {
namespace {
constexpr unsigned surface=0x101b2c, card=0x152338, raised=0x20384d, line=0x2b4058, dark=0x0b1626;
constexpr unsigned cyan=0x62d7e9, amber=0xffc477, red=0xff9a9d, subdued=0x71879f;
using fontdata::Glyph;
struct FaceData {const Glyph* glyphs; std::vector<unsigned char> data;};
std::vector<unsigned char> decode64(const char* p) {
    std::vector<unsigned char> out; unsigned val=0,bits=0;
    for(;*p&&*p!='=';++p) {
        unsigned n=*p>='A'&&*p<='Z'?*p-'A':*p>='a'&&*p<='z'?*p-'a'+26:*p>='0'&&*p<='9'?*p-'0'+52:*p=='+'?62:63;
        val=(val<<6)|n;bits+=6;if(bits>=8){bits-=8;out.push_back(static_cast<unsigned char>(val>>bits));}
    }
    return out;
}
const FaceData& font(Font f) {
    static const FaceData faces[]={{fontdata::small_glyphs,decode64(fontdata::small_data)},{fontdata::body_glyphs,decode64(fontdata::body_data)},{fontdata::strong_glyphs,decode64(fontdata::strong_data)},{fontdata::heading_glyphs,decode64(fontdata::heading_data)},{fontdata::mono_glyphs,decode64(fontdata::mono_data)}};
    return faces[static_cast<int>(f)];
}
unsigned char ascii(unsigned char ch) {return ch>=32&&ch<=126?ch:'?';}
// Convert UTF-8 Latin-1 glyphs to compact atlas indices, replace other bytes.
std::vector<unsigned> glyph_indices(const std::string& str){
    std::vector<unsigned> out;
    for(size_t i=0;i<str.size();++i){
        unsigned char ch=str[i];
        if(ch==0xc3&&i+1<str.size()&&(unsigned char)str[i+1]>=0x80&&(unsigned char)str[i+1]<=0xbf)out.push_back(95+((unsigned char)str[++i]-0x80));
        else out.push_back(ascii(ch)-32);
    }
    return out;
}
void block(Canvas& c,int x,int y,int w,int h,unsigned color=surface) {c.round_rect(x,y,w,h,15,line);c.round_rect(x+1,y+1,w-2,h-2,14,color);}
void focus(Canvas& c,int x,int y,int w,int h,bool selected) {c.round_rect(x,y,w,h,12,selected?cyan:line);c.round_rect(x+(selected?2:1),y+(selected?2:1),w-(selected?4:2),h-(selected?4:2),10,selected?raised:card);}
void badge(Canvas& c,int x,int y,const std::string& text,unsigned fg=green,unsigned fill=0x203b39) {
    int w=c.measure(text,Font::Small)+24;c.round_rect(x,y,w,30,15,fill);c.text(x+12,y+4,text,fg,Font::Small,w-24);
}
void section(Canvas& c,const std::string& title,const std::string& sub) {
    c.text(268,98,title,ink,Font::Heading,960);c.text(269,142,sub,muted,Font::Small,960);
}
enum class Screen {Overview,Diagnostics,Terminal,Profiles,Catalog,SSH,GitHub,Cluster,Cloud};
// Small native geometric pictograms, not borrowed artwork.
void stroke(Canvas& c,int x,int y,int x2,int y2,unsigned color,int width=2){
    int dx=std::abs(x2-x),sx=x<x2?1:-1,dy=-std::abs(y2-y),sy=y<y2?1:-1,e=dx+dy;
    for(;;){c.rect(x-width/2,y-width/2,width,width,color);if(x==x2&&y==y2)break;int d=2*e;if(d>=dy){e+=dy;x+=sx;}if(d<=dx){e+=dx;y+=sy;}}
}
void mark(Canvas& c,int x,int y,int type,unsigned color,int scale=1){
    auto l=[&](int a,int b,int d,int e){stroke(c,x+a*scale,y+b*scale,x+d*scale,y+e*scale,color,scale+1);};
    auto r=[&](int a,int b,int w,int h){c.round_rect(x+a*scale,y+b*scale,w*scale,h*scale,2*scale,color);};
    switch(type){
        case 0: for(int a:{0,9})for(int b:{0,9})r(a,b,7,7);break;
        case 1: l(0,8,4,8);l(4,8,7,2);l(7,2,11,14);l(11,14,15,7);l(15,7,19,7);break;
        case 2: l(1,2,7,8);l(7,8,1,14);l(10,14,18,14);break;
        case 3: l(0,4,6,4);l(6,4,9,7);l(9,7,18,7);l(18,7,18,16);l(18,16,0,16);l(0,16,0,4);break;
        case 4: l(1,1,1,17);l(1,1,15,1);l(15,1,15,17);l(1,17,15,17);l(5,6,11,6);l(5,10,11,10);break;
        case 5: l(9,0,17,4);l(17,4,17,10);l(17,10,9,18);l(9,18,1,10);l(1,10,1,4);l(1,4,9,0);l(5,9,8,12);l(8,12,13,6);break;
        case 6: l(3,3,3,15);l(3,10,15,3);r(0,0,6,6);r(0,12,6,6);r(12,0,6,6);break;
        case 8: l(2,13,16,13);l(2,13,0,9);l(0,9,3,5);l(3,5,7,5);l(7,5,9,1);l(9,1,13,1);l(13,1,16,5);l(16,5,19,8);l(19,8,16,13);break;
        case 7: l(9,3,2,13);l(9,3,16,13);l(2,13,16,13);r(6,0,6,6);r(0,11,6,6);r(13,11,6,6);break;
    }
}
void shell(Canvas& c,Screen active,bool show_shortcuts=true) {
    c.rect(0,0,W,H,bg);
    c.rect(0,0,W,84,surface);
    // Quiet gradient strip and custom terminal emblem.
    for(int y=0;y<84;++y){unsigned blend_y=unsigned(y)*18/84;c.rect(0,y,W,1,0x101b2c+blend_y*0x000101);}
    c.rect(0,83,W,1,line);
    c.rect(0,0,150,3,green);c.rect(150,0,100,3,cyan);
    c.round_rect(25,17,52,52,15,0x25445a);c.round_rect(27,19,48,48,13,0x112f40);
    mark(c,31,25,2,green,2);

    c.text(87,14,"DevOpsNX2",ink,Font::Heading,330);
    c.text(89,52,"Native DevOps workspace",muted,Font::Small,330);
    c.text(887,32,"@amariscalc",cyan,Font::Body,155);
    badge(c,1058,25,"v0.3.1",ink,raised);
    badge(c,1151,25,"Preview",amber,0x392f21);
    c.round_rect(20,100,226,532,16,surface);
    const char* names[]={"Overview","Diagnostics","Terminal","Profiles","CLI library","SSH","GitHub","Clusters","Cloud"};
    const char* shortkeys[]={"B","","","-","ZL","ZR","","",""};
    for(int i=0;i<9;++i){
        int y=110+i*42; bool sel=int(active)==i;
        if(sel){c.round_rect(30,y,206,38,12,raised);c.round_rect(30,y+5,4,28,2,cyan);}
        mark(c,45,y+10,i,sel?cyan:subdued);
        c.text(78,y+6,names[i],sel?ink:muted,Font::Body,(!sel&&show_shortcuts&&active==Screen::Terminal&&shortkeys[i][0])?115:148);
        if(!sel && show_shortcuts && active==Screen::Terminal && shortkeys[i][0]) {int w=c.measure(shortkeys[i],Font::Small)+14;c.round_rect(226-w,y+8,w,26,7,card);c.text(233-w,y+10,shortkeys[i],muted,Font::Small,w-9);}
    }
    c.rect(38,495,190,1,line);
    c.text(40,507,"CAPABILITIES",subdued,Font::Small,190);
    const std::pair<const char*,unsigned> svc[]={{"SSH identity check",cyan},{"GitHub / CI runs",cyan},{"Cluster explorer",cyan}};
    for(int i=0;i<3;++i) {
        int y=530+24*i;c.round_rect(40,y+8,9,9,4,svc[i].second);
        c.text(59,y,svc[i].first,muted,Font::Small,165);
    }
    c.text(40,608,"RAM-only credentials",subdued,Font::Small,195);
    c.rect(0,646,W,74,surface);c.rect(0,646,W,1,line);
}
void hints(Canvas& c,std::initializer_list<std::pair<std::string,std::string>> controls,int y=667) {
    int x=28;
    for(const auto& item:controls) {
        int kw=c.measure(item.first,Font::Small)+18, lw=c.measure(item.second,Font::Small);
        if(x+kw+lw+30>1252) break;
        c.round_rect(x,y,kw,31,9,raised);c.text(x+9,y+6,item.first,ink,Font::Small,kw-12);
        c.text(x+kw+9,y+5,item.second,muted,Font::Small,lw+2);x+=kw+lw+30;
    }
}
void field(Canvas& c,int x,int y,int w,const std::string& name,const std::string& val,bool selected,Font face=Font::Body) {
    focus(c,x,y,w,70,selected);
    c.text(x+16,y+7,name,selected?cyan:muted,Font::Small,w-32);
    c.text(x+16,y+31,val,ink,face,w-32);
}
void paragraph(Canvas& c,int x,int y,int w,const std::string& s,unsigned color=muted,int maxlines=2) {
    std::string row; size_t start=0;
    for(int n=0;n<maxlines&&start<s.size();++n){
        size_t end=start;size_t last=start;
        while(end<s.size()&&c.measure(s.substr(start,end-start+1),Font::Body)<=w){if(s[end]==' ')last=end;++end;}
        if(end<s.size()&&last>start)end=last;
        if(end==start)++end;
        row=s.substr(start,end-start);if(n==maxlines-1&&end<s.size())row+="...";
        c.text(x,y+n*27,row,color,Font::Body,w);
        start=end;while(start<s.size()&&s[start]==' ')++start;
    }
}
}
int nav_at(int x,int y) {
    if(x<30 || x>=236 || y<110 || y>=488) return -1;
    const int row=(y-110)/42;
    return (y-110)%42<38 ? row : -1;
}
int dashboard_at(int x,int y) {
    if(y>=302 && y<372){if(x>=268&&x<756)return 0;if(x>=768&&x<1256)return 7;}
    for(int i=0;i<6;++i) {
        const int left=268+(i%3)*332, top=384+(i/3)*122;
        if(x>=left && x<left+324 && y>=top && y<top+110) return i+1;
    }
    return -1;
}
int dashboard_move(int current,int dx,int dy) {
    current=std::clamp(current,0,7);
    if(current==0) return dy>0?1:dx>0?7:0;
    if(current==7) return dy>0?3:dx<0?0:7;
    int row=(current-1)/3,col=(current-1)%3;
    col=std::clamp(col+dx,0,2);
    row+=dy;
    if(row<0) return col==2?7:0;
    return 1+3*std::clamp(row,0,1)+col;
}
void Canvas::rect(int x,int y,int w,int h,unsigned color) {
    int left=std::max(0,x), right=std::min(W,x+w), top=std::max(0,y), bottom=std::min(H,y+h);
    if(left>=right || top>=bottom)return;
    for(int py=top;py<bottom;++py)std::fill(pixels.begin()+py*W+left,pixels.begin()+py*W+right,0xff000000u|color);
}
void Canvas::round_rect(int x,int y,int w,int h,int radius,unsigned color) {
    int r=std::max(0,std::min(radius,std::min(w,h)/2));
    if(!r){rect(x,y,w,h,color);return;}
    for(int i=0;i<h;++i){
        int dy=i<r?r-i-1:i>=h-r?i-(h-r):0;
        int inset=r-int(std::sqrt(double(r*r-dy*dy)));
        rect(x+inset,y+i,w-2*inset,1,color);
    }
}
void Canvas::blend(int x,int y,unsigned color,unsigned alpha) {
    if(x<0||x>=W||y<0||y>=H||!alpha)return;
    if(alpha>=255){pixels[y*W+x]=0xff000000u|color;return;}
    uint32_t old=pixels[y*W+x], rgb=0;
    for(int shift=0;shift<=16;shift+=8) {
        unsigned v=(((color>>shift)&255)*alpha+((old>>shift)&255)*(255-alpha)+127)/255;
        rgb|=v<<shift;
    }
    pixels[y*W+x]=0xff000000u|rgb;
}
int Canvas::measure(const std::string& str,Font face) const {
    int w=0;const auto& f=font(face);for(unsigned idx:glyph_indices(str))w+=f.glyphs[idx].advance;return w;
}
void Canvas::text(int x,int y,const std::string& str,unsigned color,Font face,int width) {
    if(width<=0)return;
    const auto& f=font(face); std::string s=str;
    if(measure(s,face)>width){while(!s.empty()&&measure(s+"...",face)>width){bool cont=(static_cast<unsigned char>(s.back())&0xc0)==0x80;s.pop_back();if(cont&&!s.empty()&&static_cast<unsigned char>(s.back())==0xc3)s.pop_back();}if(measure("...",face)>width)return;s+="...";}
    const int limit=x+width;
    for(unsigned idx:glyph_indices(s)){
        const auto& g=f.glyphs[idx]; size_t p=0;
        for(size_t j=g.offset;j<g.offset+g.length;++j){
            unsigned packed=f.data[j],alpha=(packed>>4)*17,count=(packed&15)+1;
            if(alpha&&g.w)for(unsigned i=0;i<count;++i){int px=x+g.dx+int((p+i)%g.w);if(px<limit)blend(px,y+g.dy+int((p+i)/g.w),color,alpha);}
            p+=count;
        }
        x+=g.advance;
    }
}
void draw_dashboard(Canvas& c,int selected,const DashboardState& state) {
    shell(c,Screen::Overview);
    section(c,"Workspace","Connections, infrastructure and delivery");
    // Readiness is initialization only, never inferred Internet or cloud connectivity.
    const std::string labels[]={"SOCKET SERVICE","HTTPS BACKEND",state.critical?"CRITICAL CONTEXT":"ACTIVE CONTEXT"};
    const std::string vals[]={state.socket_ready?"Ready":"Unavailable",state.https_ready?"Ready to check":"Unavailable",state.active_profile.empty()?"Not selected":state.active_profile};
    const std::string details[]={"Connectivity not tested","TLS trust not tested",state.active_profile.empty()?"Local profiles only":state.service+" / "+state.environment};
    for(int i=0;i<3;++i) {
        int x=268+i*332;
        block(c,x,182,324,103);
        c.text(x+16,194,labels[i],muted,Font::Small,294);
        const unsigned color=i==0?(state.socket_ready?green:red):i==1?(state.https_ready?green:red):state.critical?red:ink;
        c.text(x+16,219,vals[i],color,Font::Strong,294);
        c.text(x+16,251,details[i],muted,Font::Small,294);
    }
    focus(c,268,302,488,70,selected==0);
    c.round_rect(284,312,51,50,10,dark);
    mark(c,291,323,1,cyan,2);
    c.text(350,310,"Network diagnostics",ink,Font::Strong,380);
    c.text(350,340,"IPv4 / DNS / TCP / TLS",muted,Font::Small,375);
    c.text(726,322,">",cyan,Font::Strong,24);
    focus(c,768,302,488,70,selected==7);
    c.round_rect(784,312,51,50,10,dark);mark(c,791,324,8,0xffc477,2);
    c.text(850,310,"Cloud inventory",ink,Font::Strong,375);
    c.text(850,340,"AWS / Azure - offline",muted,Font::Small,375);
    c.text(1224,322,">",cyan,Font::Strong,24);
    struct Tile {const char* title;int icon;const char* desc;std::string status;unsigned accent;};
    const Tile tiles[]={
        {"Terminal",2,"Commands and diagnostics","Open terminal",cyan},
        {"Connections",3,"Profiles and environments",std::to_string(state.profiles)+(state.profile_writable?" saved profiles":" profiles / read-only"),green},
        {"CLI library",4,"Cloud command reference","9 offline references",0xb2a5ff},
        {"SSH identity",5,"Trusted host-key check",state.ssh_ready?"Backend ready":"Backend unavailable",amber},
        {"GitHub",6,"Repositories and Actions","Read-only metadata",0x91b9ff},
        {"Clusters",7,"OpenShift / Kubernetes","Projects and resources",0x73e2c3}
    };
    for(int i=0;i<6;++i) {
        int x=268+(i%3)*332,y=384+(i/3)*122;
        focus(c,x,y,324,110,i+1==selected);
        const auto& t=tiles[i];
        c.round_rect(x+13,y+13,45,43,11,dark);
        mark(c,x+17,y+17,t.icon,t.accent,2);
        c.text(x+69,y+10,t.title,ink,Font::Strong,238);
        c.text(x+69,y+40,t.desc,muted,Font::Small,238);
        c.rect(x+15,y+72,294,1,line);
        c.text(x+15,y+81,t.status,t.accent,Font::Small,277);
        c.text(x+294,y+79,">",i+1==selected?cyan:subdued,Font::Strong,20);
    }
    hints(c,{{"D-pad","Navigate"},{ "A","Open"},{"X","GitHub"},{"Y","Clusters"},{ "Touch","Select a section"},{"+","Exit"}});
}
void draw_cloud_connection(Canvas& c,const CloudConnection& cfg,CloudEndpoint endpoint,const CloudPreflightResults& results,const std::string& notice){
    const auto& r=results.get(endpoint);
    shell(c,Screen::Cloud);
    section(c,std::string(cloud_provider_name(cfg.provider))+" connection",
            cfg.provider==CloudProvider::Azure?"Public cloud / preflight and sign-in check":"Public cloud / HTTPS preflight only / no sign-in");
    field(c,268,175,488,"ACTIVE PROFILE",cfg.profile.empty()?"No matching profile":cfg.profile,false);
    block(c,768,175,488,70);c.text(783,183,"SESSION",muted,Font::Small,450);c.text(783,209,"Not signed in",amber,Font::Body,450);
    if(cfg.provider==CloudProvider::AWS){
        field(c,268,255,488,"IDENTITY CENTER REGION (X)",cfg.region.empty()?"Enter region":cfg.region,false);
        field(c,768,255,488,"IDENTITY METHOD (PLANNED)","IAM Identity Center",false);
    }else{
        field(c,268,255,488,"ENTRA TENANT ID (X)",cfg.tenant.empty()?"Enter tenant GUID":cfg.tenant,false,Font::Small);
        field(c,768,255,488,"APP CLIENT ID (Y)",cfg.client.empty()?"Enter approved client GUID":cfg.client,false,Font::Small);
    }
    const CloudEndpoint choices[]={CloudEndpoint::Identity,CloudEndpoint::ControlPlane};
    for(size_t n=0;n<2;++n){
        int x=268+500*int(n);bool on=choices[n]==endpoint;
        focus(c,x,335,488,47,on);c.text(x+14,347,cloud_endpoint_label(cfg.provider,choices[n]),on?cyan:muted,Font::Body,342);
        auto state=results.get(choices[n]).state;
        const char* label=state==CheckState::Complete?"HTTPS OK":state==CheckState::Running?"Checking":state==CheckState::Failed?"Failed":state==CheckState::Cancelled?"Cancelled":state==CheckState::Unavailable?"Unavailable":"Not checked";
        c.text(x+350,349,label,state==CheckState::Complete?green:state==CheckState::Failed?red:muted,Font::Small,126);
    }
    block(c,268,392,988,70);
    c.text(282,400,"FIXED PROVIDER HTTPS TARGET",muted,Font::Small,950);
    auto url=cloud_endpoint(cfg,endpoint);
    c.text(282,426,url.empty()?"Configure matching profile and region first":url,ink,Font::Mono,950);
    block(c,268,472,988,160);
    const bool ok=r.state==CheckState::Complete,busy=r.state==CheckState::Running;
    unsigned fg=ok?green:busy?cyan:r.state==CheckState::Failed?red:muted;
    c.text(282,483,busy?"Checking TLS":ok?"HTTPS response received":r.phase,fg,Font::Strong,690);
    if(r.http_status)c.text(1050,487,"HTTP "+std::to_string(r.http_status),muted,Font::Small,180);
    const long values[]={r.dns_ms,r.tcp_ms,r.tls_ms,r.total_ms};
    const char* labels[]={"DNS","TCP","TLS","Total"};
    for(int k=0;k<4;++k){const int x=282+240*k;c.text(x,521,labels[k],muted,Font::Small,220);c.text(x,544,values[k]<0?"--":std::to_string(values[k])+" ms",ink,Font::Body,220);}
    c.text(282,584,notice.empty()?(r.message.empty()?"A checks transport only. No account or resource access is tested.":r.message):notice,muted,Font::Small,950);
    c.text(282,609,cloud_config_ready(cfg)?(cfg.provider==CloudProvider::Azure?"Configuration format valid / Minus opens Entra sign-in check":"Configuration format valid / authentication not implemented"):"Configuration incomplete / no credentials accepted",muted,Font::Small,950);
    if(busy)hints(c,{{"B","Cancel"},{"+","Exit"}});
    else {
        if(cfg.provider==CloudProvider::AWS)hints(c,{{"X","Region"},{"L/R","Endpoint"},{"A","Check HTTPS"}},649);
        else hints(c,{{"X","Tenant"},{"Y","Client ID"},{"L/R","Endpoint"},{"A","HTTPS"},{"-","Sign-in"}},649);
        hints(c,{{"ZL","Clear setup"},{"ZR","Save setup"},{"B","Inventory"},{"+","Exit"}},684);
    }
}
void draw_azure_check(Canvas& c,const CloudConnection& cfg,const LoginView& view){
    shell(c,Screen::Cloud);
    section(c,"Azure sign-in check","Microsoft Entra ID / delegated ARM identity check");
    field(c,268,175,488,"ACTIVE PROFILE",cfg.profile.empty()?"No matching profile":cfg.profile,false);
    block(c,768,175,488,70);c.text(783,183,"ACCESS",muted,Font::Small,450);c.text(783,209,"Sign-in required",amber,Font::Body,450);
    field(c,268,255,488,"TENANT ID",cfg.tenant.empty()?"Not configured":cfg.tenant,false,Font::Small);
    field(c,768,255,488,"APP CLIENT ID",cfg.client.empty()?"Not configured":cfg.client,false,Font::Small);
    const bool waiting=view.phase==LoginPhase::DeviceWaiting;
    const bool busy=view.phase==LoginPhase::DeviceStarting||view.phase==LoginPhase::DevicePolling;
    const bool ready=view.phase==LoginPhase::Ready,failed=view.phase==LoginPhase::Failed;
    block(c,268,335,988,224);
    const char* heading=ready?"Sign-in verified":failed?"Sign-in unavailable":busy?"Contacting Microsoft":waiting?"Complete your own sign-in":"Verify an approved identity";
    c.text(288,350,heading,ready?green:failed?red:cyan,Font::Strong,940);
    if(waiting){
        c.text(288,392,"OPEN THIS PAGE ON YOUR TRUSTED DEVICE",muted,Font::Small,940);
        c.text(288,416,view.verification_uri,ink,Font::Mono,940);
        c.text(288,455,"YOUR ONE-TIME CODE",muted,Font::Small,940);
        c.text(288,480,view.user_code,cyan,Font::Heading,940);
        c.text(288,526,"Do not share this code or accept a code from another person.",amber,Font::Small,940);
    }else if(ready){
        c.text(288,400,"Microsoft accepted the sign-in request.",ink,Font::Body,940);
        c.text(288,433,"Temporary RAM-only session / resource permissions not yet checked.",muted,Font::Body,940);
        c.text(288,483,"Azure RBAC permissions remain unverified.",amber,Font::Body,940);
    }else{
        paragraph(c,288,400,940,view.message.empty()?"Use an administrator-approved public client registration. Start only your own sign-in on your trusted device. No password or client secret is entered here.":view.message,ink,3);
        c.text(288,508,"No credentials are saved to storage or displayed.",muted,Font::Small,940);
    }
    block(c,268,570,988,62);
    c.text(288,580,"SCOPE: Azure Resource Manager delegated user access",muted,Font::Small,940);
    c.text(288,606,!cloud_config_ready(cfg)?"Return to setup and enter valid tenant and client IDs.":waiting?view.message:"No automatic polling / explicit read requests only.",muted,Font::Small,940);
    if(busy)hints(c,{{"B","Cancel"},{"+","Exit"}});
    else hints(c,{{"A",waiting?"Check completion":"Start check"},{"B","Return / clear"},{"+","Exit"}});
}
void draw_azure_inventory(Canvas& c,const CloudConnection& cfg,const std::string& subscription,const std::string& group,const AzureReadView& v,bool busy){
    shell(c,Screen::Cloud);
    section(c,"Azure resource inventory","Live ARM metadata / read only / Azure RBAC");
    field(c,268,175,488,"SUBSCRIPTION GUID (X)",subscription.empty()?"Enter authorized subscription":subscription,false,Font::Small);
    field(c,768,175,488,"RESOURCE GROUP (Y)",group.empty()?"Enter authorized group":group,false,Font::Small);
    block(c,268,255,988,62);
    c.text(282,265,"PROFILE: "+cfg.profile,muted,Font::Small,940);
    c.text(282,290,busy?"Reading selected resource group...":v.notice.empty()?"A requests metadata for the selected group.":v.notice,v.partial?amber:ink,Font::Small,940);
    block(c,268,327,988,268);
    c.text(282,337,"NAME",muted,Font::Small,350);c.text(665,337,"TYPE",muted,Font::Small,370);c.text(1100,337,"LOCATION",muted,Font::Small,140);
    constexpr size_t count=5;
    const size_t start=v.selected/count*count;
    for(size_t i=start;i<v.rows.size()&&i<start+count;++i){
        int y=365+int(i-start)*42;const auto& r=v.rows[i];bool on=i==v.selected;
        focus(c,282,y,960,38,on);c.text(292,y+9,r.name,ink,Font::Small,365);
        c.text(665,y+9,r.type,on?cyan:muted,Font::Small,424);
        c.text(1098,y+9,r.location,muted,Font::Small,132);
    }
    if(v.rows.empty())c.text(292,407,busy?"Waiting for Azure...":"No resource rows loaded.",muted,Font::Body,900);
    c.text(282,612,"Rows: "+std::to_string(v.rows.size())+(v.partial?" / first page only":"")+"  |  No writes or secret values",muted,Font::Small,940);
    if(busy)hints(c,{{"B","Cancel / sign out"},{"+","Exit"}});
    else hints(c,{{"X","Subscription"},{"Y","Group"},{"A","Read"},{"Up/Down","Select"},{"B","Sign out"},{"+","Exit"}});
}
void draw_cloud(Canvas& c,const CloudBrowser& b,const std::string& active,const std::string& environment,const std::string& notice){
    shell(c,Screen::Cloud);
    const auto& s=b.snapshot();const auto rows=b.rows();const auto kinds=cloud_kinds(s.provider);
    const unsigned accent=s.provider==CloudProvider::AWS?amber:0x91b9ff;
    auto state_color=[](const std::string& value){return (value=="Available"||value=="Running")?green:value=="Failed"?red:value=="Pending"||value=="Stopped"?amber:muted;};
    constexpr auto page=CloudBrowser::page_size;
    if(b.inspecting()&&b.selected()<rows.size()){
        const auto& item=*rows[b.selected()];
        const auto color=state_color(item.state);
        section(c,"Resource details",s.demo?"Fictional demo / no network":"Local inventory / offline");
        block(c,268,175,988,170);
        c.round_rect(268,175,6,170,3,accent);
        c.text(292,191,std::string(cloud_provider_name(s.provider))+"  /  "+item.kind,accent,Font::Strong,620);
        c.text(1000,193,"Result "+std::to_string(b.selected()+1)+" of "+std::to_string(rows.size()),muted,Font::Small,235);
        c.text(292,234,"RESOURCE NAME",muted,Font::Small,920);
        paragraph(c,292,264,935,item.name,ink,3);
        block(c,268,356,710,105);
        c.text(288,369,"LOCATION",muted,Font::Small,660);
        paragraph(c,288,397,665,item.location,ink,2);
        block(c,990,356,266,105);
        c.text(1010,369,"REPORTED STATE",muted,Font::Small,225);
        c.round_rect(1010,407,12,12,6,color);
        c.text(1034,397,item.state,color,Font::Strong,205);
        block(c,268,472,988,160);
        c.text(288,486,"INVENTORY SOURCE",muted,Font::Small,930);
        c.text(288,515,s.demo?"Demo / no linked profile":s.profile,ink,Font::Body,945);
        c.rect(288,552,945,1,line);
        c.text(288,571,s.demo?"Sample data":environment,accent,Font::Small,935);
        c.text(288,600,"Page "+std::to_string(b.selected()/page+1)+" of "+std::to_string((rows.size()+page-1)/page),muted,Font::Small,930);
        hints(c,{{"Up/Down","Resource"},{"L/R","Page"},{"B","Inventory"},{"+","Exit"}});
        return;
    }
    section(c,"Cloud inventory",s.demo?"Fictional demo / no network":"Local approved inventory / not live");
    const CloudProvider ps[]={CloudProvider::AWS,CloudProvider::Azure};
    for(size_t i=0;i<2;++i){
        const int x=268+500*int(i);const bool on=s.provider==ps[i];
        focus(c,x,175,488,66,on);
        mark(c,x+17,191,8,i==0?amber:0x91b9ff,2);
        c.text(x+66,185,cloud_provider_name(ps[i]),on?ink:muted,Font::Strong,380);
        c.text(x+66,213,on?"Selected provider":"Left / Right",muted,Font::Small,380);
    }
    block(c,268,251,988,64);
    c.text(282,259,s.demo?"DEMO / NOT ASSOCIATED WITH PROFILE":"INVENTORY PROFILE",accent,Font::Small,690);
    c.text(282,283,s.demo?(active.empty()?"No cloud profile active":"Active profile: "+active):s.profile,ink,Font::Body,670);
    c.text(967,283,environment.empty()?"No active category":environment,muted,Font::Small,275);
    for(size_t k=0;k<kinds.size();++k){
        int x=268+165*int(k);bool on=k==b.kind_index();focus(c,x,325,158,43,on);
        c.text(x+(158-c.measure(kinds[k],Font::Small))/2,335,kinds[k],on?cyan:muted,Font::Small,150);
    }
    block(c,268,378,630,254);block(c,908,378,348,254);
    c.text(283,389,"RESOURCES / "+std::to_string(rows.size())+" of "+std::to_string(s.items.size()),muted,Font::Small,570);
    c.text(547,389,std::string("State   ")+b.state(),accent,Font::Small,170);
    c.text(735,389,rows.empty()?"":("Page "+std::to_string(b.selected()/page+1)+" / "+std::to_string((rows.size()+page-1)/page)),muted,Font::Small,145);
    c.text(923,389,"SELECTED RESOURCE",muted,Font::Small,310);
    if(rows.empty())paragraph(c,283,430,595,b.filtered()?"No matches. Press B to clear all filters.":"This inventory is empty.",muted,3);
    const size_t selected=b.selected();
    const auto first=selected/page*page;
    for(size_t i=first;i<rows.size()&&i<first+page;++i){
        int y=415+int(i-first)*46;const auto& r=*rows[i];
        unsigned fg=state_color(r.state);
        focus(c,280,y,606,42,i==selected);
        c.round_rect(291,y+10,8,22,4,fg);c.text(308,y+1,r.name,ink,Font::Body,375);
        c.text(308,y+23,r.kind+" / "+r.location,muted,Font::Small,375);
        c.text(710,y+10,r.state,fg,Font::Small,160);
    }
    if(selected<rows.size()){
        const auto& r=*rows[selected];
        c.text(923,420,r.name,ink,Font::Strong,310);
        c.text(923,456,"Kind: "+r.kind,muted,Font::Small,310);
        c.text(923,485,"Location: "+r.location,ink,Font::Body,310);
        c.text(923,515,"Reported: "+r.state,state_color(r.state),Font::Body,310);
        c.text(923,549,"Offline / not verified",muted,Font::Small,310);
        c.text(923,584,std::to_string(selected+1)+" / "+std::to_string(rows.size())+" visible rows",muted,Font::Small,310);
    }else paragraph(c,923,430,310,"No resource selected.",muted,2);
    const auto search=b.query().empty()?"Search by name or location":"Search   "+b.query();
    c.text(283,605,search,b.query().empty()?muted:cyan,Font::Small,600);
    hints(c,{{"Left/Right","Provider"},{"L/R","Kind"},{"Up/Down","Select"},{"ZL","Search"},{"ZR","State"}},649);
    hints(c,{{"-","Details"},{"A","Connection"},{"X","Load TSV"},{"Y","Demo"},{"B",b.filtered()?"Clear filters":"Back"},{"+","Exit"}},684);
    c.text(880,650,notice,amber,Font::Small,375);
}
void draw_cluster(Canvas& c,const ClusterBrowser& browser,const std::string& notice){
    shell(c,Screen::Cluster);
    section(c,"Cluster explorer","OpenShift / Kubernetes  |  Offline snapshot / read-only");
    const auto& s=browser.snapshot();
    block(c,268,182,988,79);
    c.text(285,194,"PROJECT / NAMESPACE",muted,Font::Small,540);
    c.text(285,222,browser.current_namespace().empty()?"No snapshot":browser.current_namespace(),ink,Font::Strong,600);
    const std::string source=s.demo?"DEMO DATA":s.namespaces.empty()?"NOT LOADED":"LOCAL FILE";
    badge(c,1050,201,source,amber,0x392f21);
    const char* tabs[]={"Pods","Deployments","Services","Routes","PVCs","ConfigMaps","Secrets"};
    for(size_t i=0;i<cluster_kind_count;++i){
        int x=268+142*int(i);bool selected=size_t(browser.kind())==i;
        focus(c,x,274,136,49,selected);
        c.text(x+8,289,tabs[i],selected?cyan:muted,Font::Small,120);
    }
    const auto rows=browser.rows();
    block(c,268,335,624,297);block(c,904,335,352,297);
    c.text(285,348,"RESOURCE",muted,Font::Small,343);
    c.text(680,348,"STATUS",muted,Font::Small,185);
    const auto at=browser.selected();size_t first=(at/5)*5;
    auto color=[](const ClusterResource& r){
        if(r.kind==ResourceKind::Services||r.kind==ResourceKind::ConfigMaps||r.kind==ResourceKind::Secrets)return cyan;
        if(r.status=="Failed"||r.status=="Not ready"||r.status=="Lost"||r.status=="Not admitted")return red;
        if(r.status=="Pending"||r.status=="Unknown"||(r.status=="Running"&&r.ready<r.total))return amber;
        return r.status=="Ready"||r.status=="Running"||r.status=="Succeeded"||r.status=="Admitted"||r.status=="Bound"?green:muted;
    };
    const auto access=browser.access();
    const std::string access_label=access==ResourceAccess::Listed?"Listed in snapshot":access==ResourceAccess::Forbidden?"Access denied (recorded)":access==ResourceAccess::Unavailable?"Unavailable (recorded)":"Access not recorded";
    if(rows.empty()){
        const std::string msg=access==ResourceAccess::Forbidden?"The source recorded a permission denial (403).":access==ResourceAccess::Unavailable?"The source recorded that this resource API was unavailable.":access==ResourceAccess::Listed?"No resources in the exported list.":"No items recorded; access and empty state are unknown.";
        paragraph(c,285,387,590,msg,access==ResourceAccess::Forbidden?amber:muted,3);
    }
    for(size_t i=first;i<rows.size()&&i<first+5;++i){
        const auto& r=*rows[i];int y=377+int(i-first)*44;
        focus(c,280,y,600,40,i==at);
        c.text(292,y+8,r.name,ink,Font::Body,380);
        c.text(680,y+9,r.status,color(r),Font::Small,185);
    }
    c.text(285,606,(rows.empty()?"0 items":std::to_string(at+1)+" of "+std::to_string(rows.size()))+" / "+access_label,muted,Font::Small,580);
    c.text(921,348,"RESOURCE DETAILS",muted,Font::Small,315);
    if(at<rows.size()){
        const auto& r=*rows[at];
        paragraph(c,921,379,316,r.name,ink,2);
        c.text(921,439,r.status,color(r),Font::Strong,310);
        if(r.kind==ResourceKind::Routes){
            c.text(921,472,"Host",muted,Font::Small,310);
            c.text(921,493,r.detail,ink,Font::Small,310);
            c.text(921,522,"Target service",muted,Font::Small,310);
            c.text(921,543,r.secondary,ink,Font::Body,310);
            c.text(921,578,"TLS: "+r.tertiary,muted,Font::Body,310);
        }else if(r.kind==ResourceKind::PVCs){
            c.text(921,478,"Requested / capacity",muted,Font::Small,310);
            c.text(921,503,r.detail+" / "+r.secondary,ink,Font::Strong,310);
            c.text(921,567,"Storage class",muted,Font::Small,310);
            c.text(921,589,r.tertiary,ink,Font::Body,310);
        }else if(r.kind==ResourceKind::ConfigMaps){
            c.text(921,478,"Key count (if exported)",muted,Font::Small,310);
            c.text(921,503,r.detail,ink,Font::Heading,310);
            c.text(921,567,"Snapshot metadata only",muted,Font::Small,310);
        }else if(r.kind==ResourceKind::Secrets){
            c.text(921,478,"Secret type",muted,Font::Small,310);
            paragraph(c,921,503,310,r.detail,ink,2);
            c.text(921,567,"No values in snapshot",muted,Font::Small,310);
        }else{
            c.text(921,478,r.kind==ResourceKind::Services?"Declared ports":r.kind==ResourceKind::Pods?"Ready containers":"Ready / desired replicas",muted,Font::Small,310);
            c.text(921,503,r.kind==ResourceKind::Services?std::to_string(r.total):std::to_string(r.ready)+" / "+std::to_string(r.total),ink,Font::Heading,310);
            c.text(921,567,"Namespace",muted,Font::Small,310);
            c.text(921,589,r.space,ink,Font::Body,310);
        }
    }else paragraph(c,921,379,310,"Select a resource to view its summary.",muted,3);
    c.text(690,194,notice.empty()?"":notice,muted,Font::Small,345);
    hints(c,{{"ZL/ZR","Namespace"},{"L/R","Resource"},{"Up/Down","Select"},{"X","Load file"},{"A","Permissions"},{"Y","Demo"},{"B","Back"},{"+","Exit"}});
}
void draw_cluster_login(Canvas& c,const std::string& endpoint,const LoginView& v,bool token,bool id_token){
    shell(c,Screen::Cluster);
    section(c,"Cluster sign-in","Authentication method / selected connection");
    field(c,268,182,988,"CLUSTER API",endpoint.empty()?"No cluster profile selected":endpoint,false,Font::Mono);
    const LoginMethod methods[]={LoginMethod::Token,LoginMethod::Password,LoginMethod::Device};
    for(size_t i=0;i<3;++i){
        int x=268+331*int(i);bool on=v.method==methods[i];
        focus(c,x,265,321,58,on);
        c.text(x+13,283,login_method(methods[i]),on?cyan:muted,Font::Body,295);
    }
    block(c,268,335,988,297);
    c.text(285,349,token?"SESSION LOADED / RAM ONLY":"NO SESSION",token?green:muted,Font::Small,930);
    if(!v.authority.empty())c.text(285,377,"Provider: "+v.authority,ink,Font::Small,940);
    if(v.phase==LoginPhase::DeviceWaiting||v.phase==LoginPhase::DevicePolling){
        c.text(285,409,"Open this trusted verification site on your phone:",muted,Font::Small,940);
        paragraph(c,285,434,940,v.verification_uri,ink,2);
        c.text(285,490,v.user_code,green,Font::Heading,940);
        paragraph(c,285,545,940,v.message,muted,2);
    }else{
        std::string message=v.message;
        if(message.empty())message=v.method==LoginMethod::Token?"Enter an existing access token.":v.method==LoginMethod::Password?"Enter your trusted OpenShift OAuth origin and username. Password is requested only after a Basic challenge.":"Use an administrator-approved device authorization endpoint, token endpoint and public client ID.";
        paragraph(c,285,420,940,message,ink,3);
        if(v.method==LoginMethod::Device)c.text(285,550,id_token?"Token type: OIDC ID token (ZL toggles)":"Token type: access token (ZL toggles)",muted,Font::Body,940);
        else c.text(285,550,"No credentials saved to profiles or microSD.",muted,Font::Body,940);
    }
    bool busy=v.phase==LoginPhase::Probing||v.phase==LoginPhase::SigningIn||v.phase==LoginPhase::DeviceStarting||v.phase==LoginPhase::DevicePolling;
    if(busy)hints(c,{{"B","Cancel"},{"+","Exit"}});
    else if(v.phase==LoginPhase::DeviceWaiting)hints(c,{{"A","Check sign-in"},{"B","Cancel"},{"+","Exit"}});
    else hints(c,{{"L/R","Method"},{"A",v.phase==LoginPhase::Ready?"Continue":"Sign in"},{"X","Remove token"},{"ZL","Token type"},{"B","Back"},{"+","Exit"}});
}
void draw_cluster_live(Canvas& c,const std::string& endpoint,const LiveQuery& q,const LiveState& s,size_t selected,const std::string& filter){
    shell(c,Screen::Cluster);
    section(c,q.projects?"Project directory":"Live resources",endpoint.empty()?"No cluster endpoint selected":endpoint);
    const auto visible=live_visible_names(s,filter);
    const bool ready=s.phase==LivePhase::Ready;
    const unsigned state_color=ready?green:s.phase==LivePhase::Loading?cyan:s.phase==LivePhase::Idle?muted:amber;
    const char* status=ready?"Received":s.phase==LivePhase::Loading?"Loading":s.phase==LivePhase::Idle?"Not requested":s.phase==LivePhase::Forbidden?"Forbidden":s.phase==LivePhase::Unauthorized?"Unauthorized":s.phase==LivePhase::Unsupported?"Unsupported":s.phase==LivePhase::Expired?"Expired":"Failed";
    field(c,268,175,432,q.projects?"DIRECTORY":"PROJECT / NAMESPACE (X)",q.projects?(q.openshift?"OpenShift projects":"Kubernetes namespaces"):(q.space.empty()?"Select a project":q.space),false);
    block(c,710,175,261,70);
    c.text(725,183,"CURRENT PAGE",muted,Font::Small,230);
    c.text(725,209,ready?"Page "+std::to_string(s.number)+" / "+std::to_string(s.page.names.size())+" names":"-",ink,Font::Body,230);
    block(c,981,175,275,70);
    c.text(996,183,"REQUEST",muted,Font::Small,245);
    c.round_rect(997,217,10,10,5,state_color);
    c.text(1017,207,status,state_color,Font::Body,225);
    if(q.projects){
        block(c,268,255,988,44);
        mark(c,282,268,3,cyan);c.text(313,264,"Choose a project with Right  /  Left: resources",ink,Font::Body,920);
    }else{
        const char* labels[]={"Pods","Deployments","Services","Routes","PVCs","ConfigMaps","Secrets"};
        for(size_t k=0;k<cluster_kind_count;++k){
            const int x=268+142*int(k);bool on=size_t(q.kind)==k;
            focus(c,x,255,136,44,on);
            c.text(x+(136-c.measure(labels[k],Font::Small))/2,267,labels[k],on?cyan:muted,Font::Small,130);
        }
    }
    block(c,268,309,988,43);
    c.text(283,319,filter.empty()?"ZL  Filter names on this page":"ZL  Clear filter: "+filter,filter.empty()?muted:cyan,Font::Small,650);
    c.text(1000,319,ready?std::to_string(visible.size())+" / "+std::to_string(s.page.names.size())+" visible":"No list loaded",muted,Font::Small,235);
    block(c,268,362,988,270);
    c.text(283,373,q.projects?"PROJECT NAME":"RESOURCE NAME",muted,Font::Small,630);
    c.text(1052,373,s.http?"HTTP "+std::to_string(s.http):"Metadata only",muted,Font::Small,190);
    if(ready){
        if(visible.empty())paragraph(c,283,415,930,s.page.names.empty()?"No names returned on this page.":"No names match this filter. Press ZL to clear or Y for the next page.",muted,2);
        if(!visible.empty())selected=std::min(selected,visible.size()-1);
        for(size_t n=(selected/5)*5;n<visible.size()&&n<(selected/5)*5+5;++n){
            int y=398+int(n-(selected/5)*5)*40;focus(c,281,y,962,36,n==selected);
            mark(c,292,y+9,q.projects?3:7,n==selected?cyan:subdued);
            c.text(325,y+5,visible[n],ink,Font::Body,870);
            if(n==selected)c.text(1214,y+5,">",cyan,Font::Body,20);
        }
        const auto range=visible.empty()?"0 visible":std::to_string(selected+1)+" of "+std::to_string(visible.size())+" visible";
        c.text(283,605,range+"  /  "+(s.page.continuation.empty()?"Last page":"Y: Next page")+"  /  Names only, no health data",muted,Font::Small,930);
    }else paragraph(c,283,415,930,live_message(s.phase),state_color,3);
    if(s.phase==LivePhase::Loading)hints(c,{{"B","Cancel"},{"+","Exit"}});
    else if(q.projects)hints(c,{{"A","List"},{"Up/Down","Select"},{"Right","Open"},{"ZL","Filter"},{"Y","Next"},{"Left","Resources"},{"B","Back"},{"+","Exit"}});
    else {hints(c,{{"A","List"},{"X","Project"},{"L/R","Kind"},{"Up/Down","Select"},{"Right","Details"}},649);
          hints(c,{{"ZL","Filter"},{"ZR","Named GET"},{"Y","Next"},{"Left","Projects"},{"B","Back"},{"+","Exit"}},684);}
}
void draw_cluster_detail(Canvas& c,const LiveQuery& q,const DetailState& s,size_t offset){
    shell(c,Screen::Cluster);
    section(c,"Resource details","Server-generated table / named read-only request");
    field(c,268,175,988,"RESOURCE NAME",s.name,false,Font::Mono);
    field(c,268,255,488,"PROJECT / NAMESPACE",q.space,false);
    field(c,768,255,488,"RESOURCE TYPE",access_resource(q.kind),false);
    block(c,268,335,665,297);
    block(c,943,335,313,297);
    c.text(285,350,s.phase==LivePhase::Ready?"REPORTED FIELDS":"REQUEST STATUS",muted,Font::Small,630);
    c.text(960,350,"AT A GLANCE",muted,Font::Small,280);
    if(s.phase==LivePhase::Ready){
        if(!s.fields.empty())offset=std::min(offset,s.fields.size()-1);
        for(size_t i=offset;i<s.fields.size()&&i<offset+5;++i){
            int y=382+int(i-offset)*43;
            c.round_rect(281,y,639,39,7,(i%2)?surface:card);
            c.text(294,y+9,s.fields[i].label,muted,Font::Small,218);
            c.text(520,y+7,s.fields[i].value,ink,Font::Body,385);
        }
        const std::string range=s.fields.empty()?"0 fields":std::to_string(offset+1)+"-"+std::to_string(std::min(offset+5,s.fields.size()))+" of "+std::to_string(s.fields.size())+" fields";
        c.text(285,605,range,muted,Font::Small,630);
        size_t shown=0;
        for(const auto& f:s.fields){
            if(f.label!="Status"&&f.label!="Ready"&&f.label!="Capacity"&&f.label!="Available"&&f.label!="Data"&&f.label!="Type"&&f.label!="Age")continue;
            int y=382+int(shown)*65;
            c.round_rect(957,y,285,58,8,card);
            c.text(969,y+5,f.label,muted,Font::Small,260);
            const auto& v=f.value;
            unsigned fg=(v=="Running"||v=="Bound"||v=="Succeeded")?green:(v=="Pending"||v=="Not ready")?amber:(v=="Failed"||v=="Lost")?red:ink;
            c.text(969,y+26,v,fg,Font::Body,260);
            if(++shown==3)break;
        }
        if(!shown)c.text(960,385,"No summary fields supplied.",muted,Font::Small,279);
        c.text(960,605,"Server reported / not assessed",muted,Font::Small,285);
    }else{
        const std::string msg=s.http==404?"Object not found or named endpoint unavailable.":s.http==406?"Server does not support table output. No full-object fallback.":s.http==403?"Named GET forbidden (403) by the server.":live_message(s.phase);
        paragraph(c,285,399,630,msg,s.phase==LivePhase::Forbidden?amber:muted,4);
        c.text(960,389,s.http?"HTTP "+std::to_string(s.http):"No response",amber,Font::Body,280);
        paragraph(c,960,433,278,"No resource health information received.",muted,3);
    }
    if(s.phase==LivePhase::Loading)hints(c,{{"B","Cancel"},{"+","Exit"}});
    else hints(c,{{"A","Refresh"},{"Up/Down","Scroll"},{"B","Resource list"},{"+","Exit"}});
}
void draw_cluster_access(Canvas& c,const std::string& endpoint,const AccessQuery& q,bool token,const ClusterAccessState& state){
    shell(c,Screen::Cluster);
    section(c,"Cluster permissions","Live self-review / selected profile / no resource changes");
    field(c,268,182,988,"TLS ENDPOINT (SELECTED PROFILE)",endpoint.empty()?"Select a Kubernetes / OpenShift profile first":endpoint,false,Font::Mono);
    field(c,268,265,488,"NAMESPACE / PROJECT (X)",q.space.empty()?"Enter namespace":q.space,false,Font::Mono);
    field(c,768,265,488,"AUTHENTICATION (Y)",token?"Loaded / RAM only":"Not loaded",false);
    field(c,268,347,488,"RESOURCE (L / R)",access_resource(q.kind),false);
    field(c,768,347,488,"VERB (ZL / ZR)",access_verb(q.verb),false);
    block(c,268,430,988,202);
    c.text(285,443,"AUTHORIZATION RESULT",muted,Font::Small,670);
    if(state.http)c.text(1050,443,"HTTP "+std::to_string(state.http),muted,Font::Small,180);
    unsigned color=state.decision==AccessDecision::Allowed?green:state.decision==AccessDecision::NotAllowed?amber:ink;
    paragraph(c,285,478,940,access_message(state.decision),color,2);
    paragraph(c,285,544,940,"Only this selected namespace, kind and verb. A review is not an operation or a resource listing.",muted,2);
    if(endpoint.empty())c.text(285,600,"Choose a saved profile in Connections, then reopen Clusters.",amber,Font::Small,920);
    if(state.decision==AccessDecision::Checking)hints(c,{{"B","Cancel"},{"+","Exit"}});
    else hints(c,{{"X","Namespace"},{"Y","Sign in"},{"L/R","Resource"},{"ZL/ZR","Verb"},{"A","Check"},{"Right","Live"},{"B","Back"},{"+","Exit"}});
}
void draw_github(Canvas& c,const std::string& target,const GitHubState& state,const std::string& access) {
    shell(c,Screen::GitHub);
    section(c,"GitHub","Repository browser / read-only  |  "+access);
    field(c,268,182,988,"OWNER / REPOSITORY",target.empty()?"Enter owner/repository with X":target,!state.busy,Font::Mono);
    block(c,268,265,988,96);
    c.text(285,277,"REQUEST STATUS",muted,Font::Small,550);
    c.text(285,306,state.message.empty()?"Press A to request repository metadata.":state.message,state.complete?green:ink,Font::Body,950);
    if(state.status)c.text(1050,277,"HTTP "+std::to_string(state.status),muted,Font::Small,180);
    block(c,268,374,988,258);
    c.text(285,388,state.complete?state.repo.name:"Repository details",ink,Font::Strong,950);
    paragraph(c,285,426,950,state.complete?(state.repo.description.empty()?"No description":state.repo.description):"No repository loaded. Use ZL to set or remove a session-only fine-grained token after choosing a repository.",muted,2);
    c.rect(285,492,954,1,line);
    const std::string labels[]={"Default branch","Language","Stars","Forks","Open issues / PRs"};
    const std::string values[]={state.repo.branch,state.repo.language,state.repo.stars,state.repo.forks,state.repo.issues};
    for(int i=0;i<5;++i){
        int x=285+i*190;
        c.text(x,506,labels[i],muted,Font::Small,185);
        c.text(x,534,values[i].empty()?"--":values[i],ink,Font::Strong,185);
    }
    c.text(285,594,"api.github.com / verified TLS / no redirects / session only",muted,Font::Small,950);
    if(state.busy)hints(c,{{"B","Cancel"},{"+","Exit"}});
    else hints(c,{{"X","Edit repository"},{"A","Fetch metadata"},{"ZL","Token"},{"Y","Actions"},{"B","Back"},{"+","Exit"}});
}
namespace {
unsigned ci_color(const std::string& value){
    if(value=="success")return green;
    if(value=="failure"||value=="timed_out"||value=="action_required"||value=="startup_failure"||value=="stale")return red;
    if(value=="in_progress"||value=="queued"||value=="waiting"||value=="requested"||value=="pending")return amber;
    return muted;
}
std::string ci_display(std::string value){
    if(value.empty())return "--";
    for(char& c:value)if(c=='_')c=' ';
    if(value[0]>='a'&&value[0]<='z')value[0]=char(value[0]-'a'+'A');
    return value;
}
void ci_progress(Canvas& c,int x,int y,int width,const StepProgress& p){
    c.round_rect(x,y,width,8,4,line);
    if(!p.total)return;
    const size_t counts[]={p.success,p.failed,p.other_completed};
    const unsigned colors[]={green,red,subdued};
    size_t sum=0;
    for(int k=0;k<3;++k){
        int left=int(sum*size_t(width)/p.total);sum+=counts[k];
        int right=int(sum*size_t(width)/p.total);
        if(right>left)c.rect(x+left,y,right-left,8,colors[k]);
    }
}
}
void draw_actions(Canvas& c,const std::string& target,const GitHubState& state,size_t selected,const std::string& access,RunFilter filter) {
    shell(c,Screen::GitHub);
    section(c,"GitHub Actions","Workflow runs / read-only  |  "+access);
    field(c,268,175,988,"OWNER / REPOSITORY (X)",target.empty()?"Enter owner/repository":target,false,Font::Mono);
    const auto visible=visible_run_indices(state,filter);
    for(size_t k=0;k<run_filter_count;++k){
        const auto f=static_cast<RunFilter>(k);const bool on=f==filter;int x=268+198*int(k);
        focus(c,x,255,190,49,on);
        c.text(x+12,267,run_filter_label(f),on?cyan:muted,Font::Small,145);
        const auto count=state.complete&&!state.busy?std::to_string(visible_run_indices(state,f).size()):"--";
        c.text(x+153,267,count,on?cyan:ink,Font::Small,28);
    }
    block(c,268,314,988,48);
    const std::string status=state.complete?std::to_string(visible.size())+" visible / "+std::to_string(state.workflows.items.size())+" loaded of "+state.workflows.total+" reported":state.message.empty()?"Press A to request recent workflow runs.":state.message;
    c.text(282,327,status,state.complete?green:muted,Font::Small,820);
    if(state.status)c.text(1115,327,"HTTP "+std::to_string(state.status),muted,Font::Small,130);
    block(c,268,372,585,260);block(c,865,372,391,260);
    c.text(285,383,"WORKFLOW / BRANCH",muted,Font::Small,340);
    c.text(675,383,"RESULT",muted,Font::Small,155);
    if(visible.empty())paragraph(c,285,430,550,state.complete?(state.workflows.items.empty()?"No workflow runs returned.":"No runs match this filter. Use L/R to show other results."):"No runs loaded. Press A to fetch the latest page.",muted,3);
    if(!visible.empty())selected=std::min(selected,visible.size()-1);
    for(size_t n=0;n<visible.size()&&n<github_run_limit;++n){
        const auto& r=state.workflows.items[visible[n]];int y=410+int(n)*42;
        focus(c,280,y,561,39,n==selected);
        const auto result=workflow_outcome(r.status,r.conclusion);
        c.round_rect(290,y+9,8,20,4,ci_color(result));
        c.text(308,y+1,r.name.empty()?"Workflow #"+r.number:r.name,ink,Font::Body,350);
        c.text(309,y+22,"#"+r.number+" / "+(r.branch.empty()?"--":r.branch),muted,Font::Small,350);
        c.text(675,y+9,ci_display(result),ci_color(result),Font::Small,155);
    }
    c.text(882,383,"SELECTED RUN",muted,Font::Small,350);
    if(selected<visible.size()){
        const auto& r=state.workflows.items[visible[selected]];
        const auto result=workflow_outcome(r.status,r.conclusion);
        c.text(882,410,"#"+r.number+" / "+ci_display(r.event),ink,Font::Strong,350);
        c.round_rect(882,444,350,34,8,card);
        c.round_rect(893,456,10,10,5,ci_color(result));
        c.text(913,450,ci_display(result),ci_color(result),Font::Body,310);
        c.text(882,490,"Started UTC",muted,Font::Small,350);
        c.text(882,510,r.started.empty()?"--":r.started,ink,Font::Small,350);
        c.text(882,534,"Last updated UTC",muted,Font::Small,350);
        c.text(882,554,r.updated.empty()?"--":r.updated,ink,Font::Small,350);
        c.text(882,589,"Approx. elapsed: "+workflow_elapsed(r),ink,Font::Body,350);
    }else paragraph(c,882,424,350,"Select a run to inspect its outcome and timestamps.",muted,3);
    if(state.busy)hints(c,{{"B","Cancel request"},{"+","Exit"}});
    else {hints(c,{{"Up/Down","Select"},{"L/R","Filter"},{"X","Edit repo"},{"A","Refresh"},{"ZR","Jobs"}},649);
          hints(c,{{"ZL","Token"},{"Y","Repository"},{"B","Back"},{"+","Exit"}},684);}
}
void draw_jobs(Canvas& c,const std::string& target,const WorkflowRun& run,const GitHubState& state,size_t job,size_t step,const std::string& access){
    shell(c,Screen::GitHub);
    section(c,"Workflow jobs",target+" / run #"+run.number+" / "+access);
    block(c,268,175,988,78);
    c.text(285,186,run.name.empty()?"Workflow #"+run.number:run.name,ink,Font::Strong,690);
    c.text(285,218,state.message.empty()?"Press A to fetch jobs.":state.message,state.complete?green:muted,Font::Small,800);
    if(state.status)c.text(1100,186,"HTTP "+std::to_string(state.status),muted,Font::Small,140);
    const auto& jobs=state.jobs.items;
    block(c,268,263,379,369);block(c,659,263,597,369);
    c.text(285,275,state.complete?"JOBS / "+std::to_string(jobs.size())+" of "+state.jobs.total:"JOBS",muted,Font::Small,345);
    c.text(676,275,"SELECTED JOB",muted,Font::Small,550);
    if(jobs.empty())paragraph(c,285,322,340,state.complete?"No jobs returned.":"Open a run and fetch its latest-attempt jobs.",muted,4);
    if(!jobs.empty())job=std::min(job,jobs.size()-1);
    for(size_t i=0;i<jobs.size()&&i<github_job_limit;++i){
        const auto& item=jobs[i];int y=301+int(i)*48;
        focus(c,280,y,355,44,i==job);
        auto result=workflow_outcome(item.status,item.conclusion);
        c.round_rect(290,y+10,8,23,4,ci_color(result));
        c.text(308,y+2,item.name,ink,Font::Body,305);
        auto p=step_progress(item);
        c.text(308,y+25,ci_display(result)+(p.total?" / "+std::to_string(p.completed)+"/"+std::to_string(p.total)+" steps":""),ci_color(result),Font::Small,300);
    }
    if(job<jobs.size()){
        const auto& item=jobs[job];
        c.text(285,553,"Job elapsed: "+completed_elapsed(item.status,item.started,item.completed),ink,Font::Body,345);
        c.text(285,587,"L / R selects a job",muted,Font::Small,345);
        c.text(676,300,item.name,ink,Font::Strong,560);
        const auto& steps=item.steps;const auto p=step_progress(item);
        if(steps.empty())paragraph(c,676,355,550,"No steps reported for this job.",muted,3);
        else{
            c.text(676,333,std::to_string(p.completed)+" of "+std::to_string(p.total)+" steps completed",ink,Font::Small,550);
            ci_progress(c,676,357,550,p);
            c.text(676,370,std::to_string(p.success)+" success / "+std::to_string(p.failed)+" failed / "+std::to_string(p.other_completed)+" other completed",muted,Font::Small,550);
            size_t current=std::min(step,steps.size()-1),first=(current/4)*4;
            c.text(676,400,"STEP "+std::to_string(current+1)+" / "+std::to_string(steps.size()),muted,Font::Small,365);
            c.text(1090,400,"ELAPSED",muted,Font::Small,148);
            for(size_t i=first;i<steps.size()&&i<first+4;++i){
                const auto& v=steps[i];int y=425+int(i-first)*36;
                focus(c,670,y,574,33,i==current);
                auto result=workflow_outcome(v.status,v.conclusion);
                c.text(681,y+6,v.number+". "+v.name,ink,Font::Small,275);
                c.text(958,y+6,ci_display(result),ci_color(result),Font::Small,128);
                c.text(1090,y+6,completed_elapsed(v.status,v.started,v.completed),muted,Font::Small,140);
            }
            const auto& v=steps[current];
            c.text(676,579,"Started UTC: "+(v.started.empty()?std::string("--"):v.started),muted,Font::Small,550);
            c.text(676,602,"Ended UTC: "+(v.completed.empty()?std::string("--"):v.completed),muted,Font::Small,550);
        }
    }else paragraph(c,676,325,550,"Select a job to inspect its steps, outcome and timestamps.",muted,3);
    if(state.busy)hints(c,{{"B","Cancel request"},{"+","Exit"}});
    else hints(c,{{"L/R","Job"},{"Up/Down","Step"},{"A","Refresh"},{"B","Back to runs"},{"+","Exit"}});
}
void draw_diagnostics(Canvas& c,bool socket_ready,bool https_ready,const std::string& local,const DiagnosticSnapshot& r) {
    shell(c,Screen::Diagnostics);
    section(c,"Network diagnostics","Explicit checks against a fixed HTTPS endpoint");
    block(c,268,182,488,81);block(c,768,182,488,81);
    c.text(285,194,"LOCAL NETWORK",muted,Font::Small,450);
    c.text(285,223,socket_ready?local:"Socket service unavailable",socket_ready?ink:red,Font::Body,450);
    c.text(785,194,"HTTPS TARGET",muted,Font::Small,450);
    c.text(785,223,https_ready?"https://example.com/":"HTTPS backend unavailable",https_ready?ink:red,Font::Mono,450);
    const std::string labels[]={"DNS lookup","TCP connect","TLS handshake","HTTP response"};
    const long times[]={r.dns_ms,r.tcp_ms,r.tls_ms,r.total_ms};
    for(int i=0;i<4;++i) {
        const int x=268+i*248;
        block(c,x,276,244,115);
        c.text(x+15,289,labels[i],muted,Font::Small,214);
        std::string value=times[i]>=0?std::to_string(times[i])+" ms":"--";
        if(i==3) value=r.http_status>0?std::to_string(r.http_status):"--";
        c.text(x+15,316,value,times[i]>=0?ink:muted,Font::Heading,214);
        std::string sub=i==3?"Status code":times[i]>=0?"Elapsed from start":"Not measured";
        if(i==2&&r.state==CheckState::Complete)sub="Certificate verified";
        c.text(x+15,359,sub,i==2&&r.state==CheckState::Complete?green:muted,Font::Small,214);
    }
    const bool success=r.state==CheckState::Complete, busy=r.state==CheckState::Running;
    const bool bad=r.state==CheckState::Failed||r.state==CheckState::Unavailable;
    block(c,268,405,988,226);
    c.text(285,419,"HTTPS result",ink,Font::Strong,428);
    const unsigned color=success?green:bad?red:busy?cyan:muted;
    const unsigned fill=success?0x203b39:bad?0x422a32:raised;
    const std::string phase=r.phase.empty()?"Not started":r.phase;
    badge(c,1232-c.measure(phase,Font::Small)-24,418,phase,color,fill);
    c.text(285,461,r.message.empty()?"Press A to run the check. No traffic is sent automatically.":r.message,ink,Font::Body,950);
    c.rect(285,496,954,1,line);
    c.text(285,510,"Total elapsed",muted,Font::Small,290);
    c.text(285,535,r.total_ms>=0?std::to_string(r.total_ms)+" ms":"--",ink,Font::Strong,290);
    c.text(605,510,"TLS verification",muted,Font::Small,290);
    c.text(605,535,success?"Verified":"Not confirmed",success?green:muted,Font::Strong,290);
    c.text(925,510,"curl result",muted,Font::Small,290);
    c.text(925,535,r.curl_code>=0?std::to_string(r.curl_code):"--",ink,Font::Strong,290);
    c.text(285,590,"HEAD only / no redirects / certificate and hostname checks required",muted,Font::Small,950);
    if(busy) hints(c,{{"B","Cancel check"},{"+","Exit"}});
    else hints(c,{{"A","Run HTTPS check"},{"Y","Refresh local IPv4"},{"B","Back"},{"+","Exit"}});
}
void draw_command_palette(Canvas& c,const CommandPalette& p) {
    shell(c,Screen::Terminal,false);section(c,"Command palette","Select a local command or an offline provider reference");
    const auto& groups=palette_groups();
    for(size_t n=0;n<groups.size();++n) {
        const int x=268+int(n)*124;const bool sel=!p.searching()&&n==p.group();
        focus(c,x,182,120,48,sel);
        c.text(x+13,195,groups[n],sel?cyan:muted,Font::Small,98);
    }
    block(c,268,244,568,388);block(c,848,244,408,388);
    c.text(285,257,p.searching()?"Matching commands":p.group()==7?"Recent commands":"Available commands",ink,Font::Strong,522);
    const auto& entries=p.entries();
    const auto top=p.page_start();
    for(size_t n=top;n<entries.size()&&n<top+CommandPalette::page_size;++n) {
        const int y=294+int(n-top)*48;
        focus(c,283,y,538,43,n==p.cursor());
        c.text(298,y+10,entries[n],ink,Font::Mono,506);
    }
    if(entries.empty()) paragraph(c,285,306,516,p.group()==7&&!p.searching()?"No recent commands yet. Select an available command first.":"No matches. Press X to search again or L/R to browse.");
    c.text(285,598,entries.empty()?"0 commands":std::to_string(top+1)+"-"+std::to_string(std::min(entries.size(),top+CommandPalette::page_size))+" of "+std::to_string(entries.size()),muted,Font::Small,520);
    const auto command=p.selected();
    c.text(866,257,"Selected command",ink,Font::Strong,372);
    if(!command.empty()){
        const auto* ref=find_reference(command);
        badge(c,866,299,ref?"Offline reference":"Local command",ref?amber:green,ref?0x392f21:0x203b39);
        paragraph(c,866,348,368,command,ink,2);
        if(ref) {
            c.text(866,421,"Purpose",muted,Font::Small,368);
            paragraph(c,866,447,368,ref->purpose,ink,2);
            c.text(866,515,"Prerequisite",muted,Font::Small,368);
            paragraph(c,866,541,368,ref->requirement,muted,2);
        } else {
            const std::string desc=command=="tls sync"?"Explicit blocking DNS fallback. The UI may pause.":command=="tls"?"Run the fixed verified HTTPS check.":command=="exit"?"Close DevOpsNX2.":command=="clear"?"Clear terminal output.":"Run this built-in action or show its local help.";
            paragraph(c,866,422,368,desc,ink,3);
        }
    } else paragraph(c,866,309,368,"Choose a command to see its purpose.");
    c.text(866,598,"No arbitrary shell or cloud execution",muted,Font::Small,372);
    if(p.group()==7&&!p.searching())hints(c,{{"L/R","Group"},{"Up/Down","Select"},{"A","Use"},{"X","Search"},{"Y","Clear recent"},{"B","Back"},{"+","Exit"}});
    else hints(c,{{"L/R","Group"},{"Up/Down","Select"},{"A","Use"},{"X","Search"},{"B","Back"},{"+","Exit"}});
}
void draw_terminal(Canvas& c,size_t selected,const std::string& status,const std::deque<Entry>& log,int scroll,const std::string& context) {
    shell(c,Screen::Terminal);section(c,"Terminal",context.empty()?"Local diagnostic session":context);
    badge(c,1000,113,status,status=="OFFLINE"?red:green,status=="OFFLINE"?0x422a32:0x203b39);
    block(c,268,182,988,450,dark);
    c.round_rect(281,195,962,43,9,card);
    for(int i=0;i<3;++i)c.round_rect(299+i*17,212,9,9,4,i==0?red:i==1?amber:green);
    c.text(358,203,"Local output",muted,Font::Small,300);
    c.text(1080,203,std::to_string(log.size())+" lines",muted,Font::Small,144);
    int end=std::max(0,int(log.size())-scroll),start=std::max(0,end-terminal_visible);
    for(int i=start;i<end;++i)c.text(299,246+(i-start)*22,log[i].text,log[i].color,Font::Mono,927);
    c.rect(290,580,944,1,line);
    c.round_rect(290,589,944,31,8,card);
    c.text(302,592,">",green,Font::Strong,22);
    c.text(328,592,shortcuts[selected],ink,Font::Mono,704);
    c.text(1090,595,"L / R select",muted,Font::Small,126);
    hints(c,{{"A","Run"},{"X","Keyboard"},{"Left/Right","Recent / menu"},{"L/R","Command"},{"Up/Down","Scroll"},{"B","Back / cancel"},{"Y","Clear"},{"+","Exit"}});
}
void draw_catalog(Canvas& c,size_t group,size_t selected) {
    shell(c,Screen::Catalog);section(c,"CLI library","Offline command references / no cloud request");
    const auto& groups=command_catalog();if(group>=groups.size()||selected>=groups[group].commands.size())return;
    const auto& g=groups[group];
    for(size_t i=0;i<groups.size();++i){
        int x=268+int(i)*248;focus(c,x,183,236,48,i==group);c.text(x+16,195,groups[i].name,i==group?cyan:ink,Font::Strong,204);
    }
    block(c,268,247,433,385);block(c,714,247,542,385);
    c.text(287,261,"Commands",ink,Font::Strong,390);
    for(size_t i=0;i<g.commands.size();++i){
        int y=303+int(i)*70;focus(c,284,y,401,59,i==selected);
        c.text(300,y+16,g.commands[i].command,ink,Font::Mono,367);
    }
    const auto& r=g.commands[selected];
    c.text(734,263,"Command reference",ink,Font::Strong,500);
    c.text(734,306,"Purpose",subdued,Font::Small,500);paragraph(c,734,330,500,r.purpose,ink);
    c.text(734,390,"Requirements",subdued,Font::Small,500);paragraph(c,734,414,500,r.requirement,ink);
    c.round_rect(730,480,510,91,11,dark);c.text(746,489,"Example output",muted,Font::Small,480);
    c.text(746,515,r.sample,green,Font::Mono,480);
    c.text(734,590,"Not executed. No account data.",muted,Font::Small,508);
    hints(c,{{"L/R","Provider"},{"Up/Down","Command"},{"A","View in terminal"},{"B","Back"},{"+","Exit"}});
}
void draw_ssh(Canvas& c,const std::string& ip,const std::string& pin,int field_idx,const std::string& phase,const std::vector<std::string>& result,bool available,long elapsed_ms) {
    shell(c,Screen::SSH);section(c,"SSH identity","Verify a trusted host key without authenticating");
    badge(c,1034,113,available?"libssh2 ready":"Unavailable",available?green:red,available?0x203b39:0x422a32);
    block(c,268,182,988,248);
    field(c,284,198,956,"Authorized LAN IPv4 / port 22",ip.empty()?"Enter address":ip,field_idx==0,Font::Mono);
    field(c,284,278,956,"Trusted SHA256 fingerprint",pin.empty()?"Enter fingerprint":pin,field_idx==1,Font::Mono);
    focus(c,284,359,956,56,field_idx==2);c.text(302,374,"Verify identity",field_idx==2?cyan:ink,Font::Strong,520);
    const bool bad=phase=="MISMATCH"||phase=="TCP FAILED"||phase=="HANDSHAKE FAILED"||phase=="TIMEOUT"||phase=="UNVERIFIED";
    const bool good=phase=="VERIFIED";
    badge(c,884,372,phase+(elapsed_ms>0?" / "+std::to_string(elapsed_ms)+" ms":""),bad?red:good?green:muted,bad?0x422a32:good?0x203b39:dark);
    block(c,268,444,988,188);
    c.text(288,453,"Result",ink,Font::Strong,900);
    int y=490;
    for(const auto& row:result){if(y>602)break;c.text(289,y,row,ink,Font::Small,943);y+=22;}
    if(result.empty())c.text(289,490,"No check yet. Obtain the fingerprint through a trusted channel.",muted,Font::Body,943);
    hints(c,{{"Up/Down","Field"},{"A","Edit / verify"},{"B","Cancel / back"},{"+","Exit"}});
}
namespace {
struct ProviderStyle { const char* mark; unsigned tint,fill; };
ProviderStyle provider_style(const std::string& service) {
    if(service=="GitHub") return {"GH",0xe7edf5,0x293d53};
    if(service=="GitHub Actions") return {"CI",0xb2a5ff,0x332c51};
    if(service=="Chromium NX2") return {"WEB",0x58e6b0,0x203b39};
    if(service=="AWS") return {"AWS",0xffc477,0x3c3024};
    if(service=="Azure") return {"AZ",0x79c6ff,0x243b51};
    if(service=="OpenShift") return {"OC",0xffa4a8,0x412b37};
    if(service=="Kubernetes") return {"K8",0xb2a5ff,0x332c51};
    return {"SSH",0x58e6b0,0x203b39};
}
void service_mark(Canvas& c,int x,int y,const std::string& name,int size=46) {
    const auto style=provider_style(name);
    c.round_rect(x,y,size,size,10,style.fill);
    const int w=c.measure(style.mark,Font::Small);
    c.text(x+(size-w)/2,y+(size-21)/2,style.mark,style.tint,Font::Small,w+2);
}
}
int profile_filter_at(int x,int y) {
    if(y<182||y>=230)return -1;
    return x>=268&&x<756?0:x>=768&&x<1256?1:-1;
}
int profile_row_at(int x,int y) {
    if(x<283||x>=773||y<269||y>=581) return -1;
    const int slot=(y-269)/78;
    return (y-269)%78<68?slot:-1;
}
void draw_profiles(Canvas& c,const ProfileStore& store,const ProfileBrowser& browser,const std::string& active,const std::string& notice,bool editing,const Profile& draft,int field_idx,bool deleting) {
    shell(c,Screen::Profiles);section(c,"Connection profiles","Filter service contexts and manage local environments");
    focus(c,268,182,488,48,false);focus(c,768,182,488,48,false);
    c.text(283,195,"L/R  Service: "+(browser.filter()?services[browser.filter()-1]:"All services"),ink,Font::Small,458);
    c.text(783,195,"Left/Right  Environment: "+(browser.environment_filter().empty()?"All":store.environment_name(browser.environment_filter())),ink,Font::Small,458);
    block(c,268,244,520,388);block(c,800,244,456,388);
    const auto& items=store.items();
    const auto list=browser.visible(store);
    const auto selected=browser.selected(store);
    const size_t top=browser.page_start();
    for(size_t pos=top;pos<list.size()&&pos<top+ProfileBrowser::page_size;++pos) {
        const auto& p=items[list[pos]];const int y=269+int(pos-top)*78;
        focus(c,283,y,490,68,pos==browser.cursor());
        service_mark(c,295,y+11,p.service);
        c.text(354,y+8,p.name,ink,Font::Strong,390);
        c.text(354,y+36,p.service+" / "+store.environment_name(p.environment),store.environment(p.environment)?store.environment(p.environment)->color:muted,Font::Small,300);
        if(p.name==active) {
            c.round_rect(682,y+37,76,23,11,0x203b39);
            c.text(694,y+38,"Active",green,Font::Small,61);
        }
    }
    if(list.empty()) {
        c.text(293,279,"No matching profiles",ink,Font::Strong,460);
        paragraph(c,293,315,450,store.writable()?"Press X to create a profile or choose another service.":"This profile file is read-only. Check the load error.");
    }
    const std::string page=list.empty()?"0 profiles":std::to_string(top+1)+"-"+std::to_string(std::min(top+ProfileBrowser::page_size,list.size()))+" of "+std::to_string(list.size());
    c.text(288,596,page+"  /  "+std::to_string(items.size())+" total",muted,Font::Small,320);
    if(!store.writable()) badge(c,662,585,"Read-only",amber,0x392f21);
    c.text(820,257,editing?"Profile editor":deleting?"Confirm deletion":"Context details",ink,Font::Strong,410);
    if(editing) {
        const std::string names[]={"Name","Service","Environment","Host (optional)","Port / protocol"};
        const std::string vals[]={draft.name.empty()?"Enter a label":draft.name,draft.service,store.environment_name(draft.environment),draft.host.empty()?"Not configured":draft.host,std::to_string(draft.port?draft.port:default_port(draft.service))+" / "+(draft.service=="SSH"?"SSH":"HTTPS")};
        for(int i=0;i<5;++i){
            const int y=290+i*55;focus(c,816,y,424,51,i==field_idx);
            c.text(827,y+2,names[i],muted,Font::Small,400);
            c.text(827,y+23,vals[i],ink,Font::Body,400);
        }
        c.text(820,568,"Metadata only. No credentials or connection.",muted,Font::Small,414);
    } else if(selected) {
        const auto& p=items[*selected];const auto style=provider_style(p.service);
        service_mark(c,818,299,p.service,58);
        c.text(890,300,p.service,style.tint,Font::Strong,338);
        c.text(890,332,store.environment_name(p.environment),store.environment(p.environment)?store.environment(p.environment)->color:muted,Font::Small,338);
        c.text(820,378,p.name,ink,Font::Heading,416);
        badge(c,820,427,p.name==active?"Active context":"Not selected",p.name==active?green:muted,p.name==active?0x203b39:dark);
        if(deleting) {
            c.round_rect(816,477,424,79,10,0x422a32);
            c.text(830,490,"Delete this local profile?",red,Font::Body,395);
            c.text(830,521,"A Confirm / B Cancel",ink,Font::Small,395);
        } else {
            const auto* env=store.environment(p.environment);
            if(env&&env->critical)c.text(1028,432,"CRITICAL",red,Font::Small,180);
            c.text(820,476,p.host.empty()?"Host not configured":p.host+":"+std::to_string(p.port?p.port:default_port(p.service)),ink,Font::Body,414);
            c.text(820,510,p.service=="SSH"?"SSH / metadata only":"HTTPS / metadata only",muted,Font::Small,414);
            const auto* integration=integration_for_service(p.service);
            c.text(820,544,integration&&!integration->available?"Planned adapter / not connected":"No connection established.",muted,Font::Small,414);
        }
    } else {
        paragraph(c,820,303,416,"Choose a profile to inspect its service and environment.");
    }
    if(!notice.empty()) c.text(820,586,notice,muted,Font::Small,410);
    if(editing)hints(c,{{"Up/Down","Field"},{"A","Edit / cycle"},{"L/R","Change"},{"Y","Save"},{"B","Cancel"},{"+","Exit"}});
    else if(deleting)hints(c,{{"A","Confirm deletion"},{"B","Cancel"},{"+","Exit"}});
    else hints(c,{{"L/R","Service"},{"Left/Right","Environment"},{"ZL","Categories"},{"A","Activate"},{"X","New"},{"Y","Edit"},{"ZR","Delete"},{"B","Back"}});
}
void draw_environments(Canvas& c,const ProfileStore& store,size_t selected,bool confirming,const std::string& notice){
    shell(c,Screen::Profiles);
    section(c,"Environments","Manage persistent categories and critical contexts");
    block(c,268,182,588,450);block(c,868,182,388,450);
    const auto& envs=store.environments();const size_t top=selected/5*5;
    c.text(287,193,"Saved categories",ink,Font::Strong,545);
    for(size_t i=top;i<envs.size()&&i<top+5;++i){
        const auto& e=envs[i];int y=234+int(i-top)*72;focus(c,284,y,556,63,i==selected);
        c.round_rect(299,y+12,12,39,5,e.color);
        c.text(325,y+5,e.name,ink,Font::Body,495);
        c.text(325,y+33,std::to_string(store.count_environment(e.id))+" profiles"+(e.critical?"  /  Critical":""),e.color,Font::Small,470);
    }
    c.text(288,601,std::to_string(envs.size())+" categories",muted,Font::Small,520);
    if(selected<envs.size()){
        const auto& e=envs[selected];
        c.text(886,195,confirming?"Confirm deletion":"Category details",ink,Font::Strong,356);
        paragraph(c,886,238,350,e.name,ink,2);
        badge(c,886,315,e.critical?"Critical context":"Standard context",e.critical?red:green,e.critical?0x422a32:0x203b39);
        c.text(886,365,std::to_string(store.count_environment(e.id))+" assigned profiles",muted,Font::Body,350);
        paragraph(c,886,407,350,confirming?"Delete this unused category? A confirms, B cancels.":selected<3?"Built-in category. Rename and recolor without losing assignments.":"Custom category. Move assigned profiles before deletion.");
    }
    if(!notice.empty())paragraph(c,886,548,350,notice,amber,2);
    if(confirming)hints(c,{{"A","Confirm"},{"B","Cancel"},{"+","Exit"}});
    else hints(c,{{"Up/Down","Select"},{"X","New"},{"Y","Rename"},{"L/R","Color"},{"A","Critical"},{"ZR","Delete"},{"B","Back"}});
}

}
