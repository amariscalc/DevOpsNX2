#pragma once
#include <string>
#include <string_view>
#include <vector>
namespace devops {
const std::vector<std::string>& palette_commands();
const std::vector<std::string>& palette_groups();
// Returns only an exact, public command from the allowlist. Never returns user text.
std::string canonical_command(std::string_view input);
class CommandPalette {
public:
    static constexpr size_t history_limit=12, page_size=6;
    void open(size_t group=0);
    void search(std::string_view input);
    void cycle(int delta);
    void move(int delta);
    void remember(std::string_view input);
    void clear_history();
    std::string selected() const;
    size_t group() const { return group_; }
    size_t cursor() const { return cursor_; }
    size_t page_start() const {return cursor_/page_size*page_size;}
    bool searching() const { return searching_; }
    const std::vector<std::string>& entries() const { return entries_; }
    const std::vector<std::string>& history() const { return history_; }
private:
    size_t group_=0,cursor_=0;
    bool searching_=false;
    std::vector<std::string> entries_,history_;
};
}
