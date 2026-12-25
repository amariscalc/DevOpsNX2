#include "command_palette.hpp"
#include "core.hpp"
#include "catalog.hpp"
#include <algorithm>
namespace devops {
namespace {
std::string_view normalized(std::string_view input) {
    if(input.size()>200 || std::any_of(input.begin(),input.end(),[](unsigned char c){return c<32||c>126;})) return {};
    auto first=input.find_first_not_of(' ');
    return first==std::string_view::npos?std::string_view{}:input.substr(first,input.find_last_not_of(' ')-first+1);
}
bool starts(std::string_view text,std::string_view prefix) {
    return text.size()>=prefix.size() && text.substr(0,prefix.size())==prefix;
}
size_t group_of(const std::string& command) {
    if(starts(command,"ssh "))return 2;
    if(starts(command,"aws "))return 3;
    if(starts(command,"az "))return 4;
    if(starts(command,"oc "))return 5;
    if(starts(command,"kubectl "))return 6;
    return 1;
}
}
const std::vector<std::string>& palette_groups() {
    static const std::vector<std::string> labels{"All","Local","SSH","AWS","Azure","OpenShift","K8s","Recent"};
    return labels;
}
const std::vector<std::string>& palette_commands() {
    static const auto items=[] {
        auto result=shortcuts;
        for(const auto& p:providers()) {
            std::string command=std::string(p.name)+" help";
            if(std::find(result.begin(),result.end(),command)==result.end())result.push_back(command);
        }
        for(const auto& group:command_catalog()) for(const auto& ref:group.commands)result.push_back(ref.command);
        return result;
    }();
    return items;
}
std::string canonical_command(std::string_view input) {
    const auto value=normalized(input);
    if(value.empty())return {};
    for(const auto& command:palette_commands())if(value==command)return command;
    for(const auto& p:providers())if(value==p.name)return std::string(p.name)+" help";
    return {};
}
void CommandPalette::open(size_t group) {
    group_=group<palette_groups().size()?group:0;cursor_=0;searching_=false;entries_.clear();
    if(group_==7){entries_=history_;return;}
    for(const auto& command:palette_commands())if(group_==0||group_of(command)==group_)entries_.push_back(command);
}
void CommandPalette::search(std::string_view input) {
    const auto query=normalized(input);
    // Keep only matched canonical strings, never the entered search text.
    searching_=true;cursor_=0;group_=0;entries_.clear();
    if(query.empty())return;
    for(const auto& command:palette_commands())if(starts(command,query))entries_.push_back(command);
}
void CommandPalette::cycle(int delta) {
    const int count=int(palette_groups().size());
    if(searching_){open(delta<0?7:0);return;}
    open(size_t((int(group_)+(delta<0?-1:1)+count)%count));
}
void CommandPalette::move(int delta) {
    if(entries_.empty()){cursor_=0;return;}
    const size_t count=entries_.size();
    cursor_=(cursor_+count+(delta<0?count-1:1))%count;
}
std::string CommandPalette::selected() const {
    return cursor_<entries_.size()?entries_[cursor_]:std::string{};
}
void CommandPalette::remember(std::string_view input) {
    const auto command=canonical_command(input);
    if(command.empty()||command=="clear"||command=="exit")return;
    history_.erase(std::remove(history_.begin(),history_.end(),command),history_.end());
    history_.insert(history_.begin(),command);
    if(history_.size()>history_limit)history_.resize(history_limit);
}
void CommandPalette::clear_history(){history_.clear();if(!searching_&&group_==7)open(7);}
}
