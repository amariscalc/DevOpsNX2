#include "command_palette.hpp"
#include <cassert>
#include <iostream>
using namespace devops;
int main() {
    CommandPalette p;
    assert(canonical_command("  aws   ").compare("aws help")==0);
    assert(canonical_command(" aws sts get-caller-identity ")=="aws sts get-caller-identity");
    assert(canonical_command("oc get pods").empty());
    assert(canonical_command("aws --token dummy").empty());
    assert(canonical_command("net\n").empty());
    assert(canonical_command(std::string(201,'a')).empty());
    p.open(3);assert(p.entries().size()==3);
    p.search("aws st");assert(p.entries().size()==1&&p.selected()=="aws sts get-caller-identity");
    p.search("not a command");assert(p.entries().empty()&&p.selected().empty());
    p.search("oc\n");assert(p.entries().empty());
    p.cycle(-1);assert(p.group()==7&&p.entries().empty());
    p.remember("net");p.remember("aws st");p.remember("unknown dummy");
    p.remember("clear");p.remember("exit");p.remember("aws --version");p.remember("net");
    p.open(7);assert(p.entries()==std::vector<std::string>({"net","aws --version"}));
    p.move(-1);assert(p.selected()=="aws --version");
    p.move(1);assert(p.selected()=="net");
    for(const auto& item:palette_commands())p.remember(item);
    assert(p.history().size()==CommandPalette::history_limit);
    p.open(7);p.move(-1);assert(p.page_start()==6);
    p.clear_history();assert(p.entries().empty()&&p.history().empty());
    p.open(99);assert(p.group()==0&&!p.entries().empty());
    p.open(6);assert(p.entries().size()==3);
    std::cout<<"Command palette, prefix matching and bounded allowlisted history checks passed\n";
}
