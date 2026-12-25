#pragma once
#include <string>
#include <vector>
namespace devops {
struct CommandReference {
    std::string command, purpose, requirement, sample;
};
struct CommandGroup { std::string name; std::vector<CommandReference> commands; };
const std::vector<CommandGroup>& command_catalog();
const CommandReference* find_reference(const std::string& command);
std::vector<std::string> reference_lines(const CommandReference& reference);
}
