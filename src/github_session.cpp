#include "github_session.hpp"
#include "github_state.hpp"
#include <cstring>
namespace devops {
void wipe_bytes(void* data,std::size_t count) noexcept{
    volatile unsigned char* p=static_cast<volatile unsigned char*>(data);
    while(count--)*p++=0;
}
static char lower_ascii(char c){return c>='A'&&c<='Z'?char(c+('a'-'A')):c;}
bool GitHubSession::matches(const std::string& target) const noexcept{
    if(!active()||target.size()!=target_.size())return false;
    for(std::size_t i=0;i<target.size();++i)if(lower_ascii(target[i])!=lower_ascii(target_[i]))return false;
    return true;
}
bool GitHubSession::assign(const std::string& target,const char* token,std::size_t length){
    clear();
    // Reject classic/broad token types and all whitespace/header delimiters.
    constexpr char prefix[]="github_pat_";
    if(!valid_repo_target(target)||!token||length<=sizeof(prefix)-1||length>max_token||
       std::memcmp(token,prefix,sizeof(prefix)-1)!=0)return false;
    for(std::size_t i=sizeof(prefix)-1;i<length;++i){
        const unsigned char c=token[i];
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return false;
    }
    target_=target;
    std::memcpy(secret_.data(),token,length);
    return true;
}
void GitHubSession::clear() noexcept{wipe_bytes(secret_.data(),secret_.size());target_.clear();}
}
