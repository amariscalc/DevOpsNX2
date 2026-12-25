#include "ui.hpp"
#include "font_atlas.hpp"
#include "core.hpp"
#include "catalog.hpp"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>
namespace devops {
namespace {
constexpr unsigned surface=0x101a2a, card=0x172437, raised=0x1e3045, line=0x293d53, dark=0x0c1522;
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
void block(Canvas& c,int x,int y,int w,int h,unsigned color=surface) {c.round_rect(x,y,w,h,15,line);c.round_rect(x+1,y+1,w-2,h-2,14,color);}
void focus(Canvas& c,int x,int y,int w,int h,bool selected) {c.round_rect(x,y,w,h,12,selected?cyan:line);c.round_rect(x+(selected?2:1),y+(selected?2:1),w-(selected?4:2),h-(selected?4:2),10,selected?raised:card);}
void badge(Canvas& c,int x,int y,const std::string& text,unsigned fg=green,unsigned fill=0x203b39) {
    int w=c.measure(text,Font::Small)+24;c.round_rect(x,y,w,30,15,fill);c.text(x+12,y+4,text,fg,Font::Small,w-24);
}
void section(Canvas& c,const std::string& title,const std::string& sub) {
    c.text(268,98,title,ink,Font::Heading,960);c.text(269,142,sub,muted,Font::Small,960);
}
enum class Screen {Terminal,Profiles,Catalog,SSH};
void shell(Canvas& c,Screen active) {
    c.rect(0,0,W,H,bg);
    c.rect(0,0,W,84,surface);
    c.rect(0,83,W,1,line);
    c.round_rect(26,19,48,48,13,0x203b39);
    c.text(34,24,">_",green,Font::Strong,36);
    c.text(87,14,"DevOpsNX2",ink,Font::Heading,330);
    c.text(89,52,"Native DevOps workspace",muted,Font::Small,330);
    badge(c,1058,25,"v0.0.7",ink,raised);
    badge(c,1151,25,"Preview",amber,0x392f21);
    c.round_rect(20,100,226,532,16,surface);
    const char* names[]={"Terminal","Profiles","CLI library","SSH"};
    const char* shortkeys[]={"B","-","ZL","ZR"};
    const char* marks[]={">_","[]","::","<>"}; 
    for(int i=0;i<4;++i){
        int y=123+i*66; bool sel=int(active)==i;
        if(sel){c.round_rect(30,y,206,55,12,raised);c.round_rect(30,y+9,4,37,2,cyan);}
        c.text(43,y+13,marks[i],sel?cyan:subdued,Font::Mono,27);
        c.text(78,y+12,names[i],sel?ink:muted,Font::Body,115);
        if(!sel && active==Screen::Terminal) {int w=c.measure(shortkeys[i],Font::Small)+14;c.round_rect(226-w,y+15,w,26,7,card);c.text(233-w,y+17,shortkeys[i],muted,Font::Small,w-9);}
    }
    c.rect(38,404,190,1,line);
    c.text(40,422,"CAPABILITIES",subdued,Font::Small,190);
    const std::pair<const char*,unsigned> svc[]={{"SSH identity check",cyan},{"Cloud references",subdued},{"Local diagnostics",subdued}};
    for(int i=0;i<3;++i) {
        int y=458+40*i;c.round_rect(40,y+8,9,9,4,svc[i].second);
        c.text(59,y,svc[i].first,muted,Font::Small,165);
    }
    c.text(40,588,"No cloud credentials",subdued,Font::Small,190);
    c.rect(0,646,W,74,surface);c.rect(0,646,W,1,line);
}
void hints(Canvas& c,std::initializer_list<std::pair<std::string,std::string>> controls) {
    int x=28;
    for(const auto& item:controls) {
        int kw=c.measure(item.first,Font::Small)+18, lw=c.measure(item.second,Font::Small);
        if(x+kw+lw+30>1252) break;
        c.round_rect(x,667,kw,31,9,raised);c.text(x+9,673,item.first,ink,Font::Small,kw-12);
        c.text(x+kw+9,672,item.second,muted,Font::Small,lw+2);x+=kw+lw+30;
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
    if(x<30 || x>=236 || y<123 || y>=387) return -1;
    const int row=(y-123)/66;
    return (y-123)%66<55 ? row : -1;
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
    int w=0;const auto& f=font(face);for(unsigned char ch:str)w+=f.glyphs[ascii(ch)-32].advance;return w;
}
void Canvas::text(int x,int y,const std::string& str,unsigned color,Font face,int width) {
    if(width<=0)return;
    const auto& f=font(face); std::string s=str;
    if(measure(s,face)>width){while(!s.empty()&&measure(s+"...",face)>width)s.pop_back();if(measure("...",face)>width)return;s+="...";}
    const int limit=x+width;
    for(unsigned char ch:s){
        const auto& g=f.glyphs[ascii(ch)-32]; size_t p=0;
        for(size_t j=g.offset;j<g.offset+g.length;++j){
            unsigned packed=f.data[j],alpha=(packed>>4)*17,count=(packed&15)+1;
            if(alpha&&g.w)for(unsigned i=0;i<count;++i){int px=x+g.dx+int((p+i)%g.w);if(px<limit)blend(px,y+g.dy+int((p+i)/g.w),color,alpha);}
            p+=count;
        }
        x+=g.advance;
    }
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
    hints(c,{{"A","Run"},{"X","Keyboard"},{"L/R","Command"},{"Up/Down","Scroll"},{"B","Cancel TLS"},{"Y","Clear"},{"+","Exit"}});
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
void draw_profiles(Canvas& c,const ProfileStore& store,size_t selection,const std::string& active,const std::string& notice,bool editing,const Profile& draft,int field_idx,bool deleting) {
    shell(c,Screen::Profiles);section(c,"Connection profiles","Organize local service contexts without credentials");
    block(c,268,182,364,450);block(c,645,182,611,450);
    c.text(287,196,"Saved profiles",ink,Font::Strong,300);
    badge(c,552,196,std::to_string(store.items().size()),muted,dark);
    const auto& items=store.items();size_t top=selection>4?selection-4:0;
    for(size_t i=top;i<items.size()&&i<top+5;++i){
        int y=237+int(i-top)*72;focus(c,283,y,334,62,i==selection);
        c.text(298,y+5,items[i].name,ink,Font::Body,303);
        c.text(298,y+32,items[i].service+" / "+items[i].environment,muted,Font::Small,265);
        if(items[i].name==active)c.round_rect(590,y+37,8,8,4,green);
    }
    if(items.empty())paragraph(c,287,250,316,"No saved profiles. Press X to create one.");
    c.text(665,196,editing?"Edit profile":"Profile details",ink,Font::Strong,540);
    if(editing){
        field(c,662,237,577,"Name",draft.name.empty()?"Enter a label":draft.name,field_idx==0);
        field(c,662,316,577,"Service",draft.service,field_idx==1);
        field(c,662,395,577,"Environment",draft.environment,field_idx==2);
        c.text(666,485,"Local metadata only. Never enter secrets.",muted,Font::Small,559);
    }else if(selection<items.size()){
        const auto& p=items[selection];
        c.text(666,242,p.name,ink,Font::Heading,568);
        badge(c,666,296,p.name==active?"Active context":"Not selected",p.name==active?green:muted,p.name==active?0x203b39:dark);
        c.text(666,350,"Service",muted,Font::Small,240);c.text(666,374,p.service,ink,Font::Strong,250);
        c.text(951,350,"Environment",muted,Font::Small,240);c.text(951,374,p.environment,ink,Font::Strong,250);
        paragraph(c,666,436,550,"Select this context to personalize the CLI library. It does not open a cloud session.");
    }else paragraph(c,666,245,550,"Create a profile to group future connections.");
    if(deleting){c.round_rect(662,511,577,56,10,0x422a32);c.text(676,525,"Delete this profile?   A Confirm / B Cancel",red,Font::Body,548);}
    if(!notice.empty())c.text(666,586,notice,muted,Font::Small,556);
    if(editing)hints(c,{{"Up/Down","Field"},{"A","Edit / cycle"},{"L/R","Change"},{"Y","Save"},{"B","Cancel"},{"+","Exit"}});
    else hints(c,{{"Up/Down","Select"},{"A","Activate"},{"X","New"},{"Y","Edit"},{"ZR","Delete"},{"B","Back"},{"+","Exit"}});
}
}
