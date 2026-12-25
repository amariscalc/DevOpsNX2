#pragma once
#include "profiles.hpp"
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
namespace devops {
constexpr int W=1280,H=720;
constexpr unsigned bg=0x0b111c, panel=0x141f30, ink=0xe0e8f4, muted=0x8e9db5, green=0x58e6b0;
struct Entry { std::string text; unsigned color; };
class Canvas {
public:
    std::vector<uint32_t> pixels=std::vector<uint32_t>(W*H);
    void rect(int x,int y,int w,int h,unsigned c);
    void label(int x,int y,const std::string& str,unsigned c,int zoom=1,int max=110);
};
void draw_terminal(Canvas&,size_t selected,const std::string& status,const std::deque<Entry>& log,int scroll,const std::string& context);
void draw_catalog(Canvas&,size_t group,size_t selected);
void draw_ssh(Canvas&,const std::string& ip,const std::string& pin,int field,const std::string& phase,const std::vector<std::string>& result,bool available,long elapsed_ms=0);
void draw_profiles(Canvas&,const ProfileStore&,size_t selection,const std::string& active,const std::string& notice,bool editing,const Profile& draft,int field,bool deleting);
}
