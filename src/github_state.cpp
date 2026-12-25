#include "github_state.hpp"
#include <cstdint>
namespace devops {
namespace {
bool leap(int year){return year%4==0&&(year%100!=0||year%400==0);}
bool timestamp(const std::string& s,int64_t& t){
    if(s.size()!=20||s[4]!='-'||s[7]!='-'||s[10]!='T'||s[13]!=':'||s[16]!=':'||s[19]!='Z')return false;
    auto part=[&](size_t p,size_t len){int v=0;for(size_t i=p;i<p+len;++i){if(s[i]<'0'||s[i]>'9')return -1;v=v*10+s[i]-'0';}return v;};
    int y=part(0,4),m=part(5,2),d=part(8,2),h=part(11,2),mi=part(14,2),sec=part(17,2);
    if(y<1970||m<1||m>12||d<1||h<0||h>23||mi<0||mi>59||sec<0||sec>59)return false;
    const int days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if(d>days[m-1]+(m==2&&leap(y)))return false;
    int64_t prior=y-1,base=1969;
    int64_t n=(y-1970)*365LL+prior/4-prior/100+prior/400-(base/4-base/100+base/400);
    for(int i=1;i<m;++i)n+=days[i-1]+(i==2&&leap(y));
    t=(n+d-1)*86400+h*3600+mi*60+sec;return true;
}
}
const char* run_filter_label(RunFilter f){
    switch(f){case RunFilter::All:return "All";case RunFilter::Success:return "Success";case RunFilter::Active:return "Active";case RunFilter::NeedsReview:return "Needs review";case RunFilter::Other:return "Other";}
    return "Unknown";
}
std::string workflow_outcome(const std::string& status,const std::string& conclusion){return status=="completed"&&!conclusion.empty()?conclusion:status;}
RunFilter run_category(const WorkflowRun& r){
    if(r.status=="completed"){
        if(r.conclusion=="success")return RunFilter::Success;
        if(r.conclusion=="failure"||r.conclusion=="timed_out"||r.conclusion=="action_required"||r.conclusion=="startup_failure"||r.conclusion=="stale")return RunFilter::NeedsReview;
    }else if(r.status=="in_progress"||r.status=="queued"||r.status=="waiting"||r.status=="requested"||r.status=="pending")return RunFilter::Active;
    return RunFilter::Other;
}
std::vector<size_t> visible_run_indices(const GitHubState& s,RunFilter f){
    std::vector<size_t> rows;
    if(!s.complete||s.busy)return rows;
    for(size_t i=0;i<s.workflows.items.size();++i)if(f==RunFilter::All||run_category(s.workflows.items[i])==f)rows.push_back(i);
    return rows;
}
StepProgress step_progress(const WorkflowJob& j){
    StepProgress p;p.total=j.steps.size();
    for(const auto& step:j.steps)if(step.status=="completed"){
        ++p.completed;
        if(step.conclusion=="success")++p.success;
        else if(step.conclusion=="failure"||step.conclusion=="timed_out"||step.conclusion=="action_required")++p.failed;
        else ++p.other_completed;
    }
    return p;
}
std::string completed_elapsed(const std::string& status,const std::string& started,const std::string& completed){
    int64_t a=0,b=0;
    if(status!="completed"||!timestamp(started,a)||!timestamp(completed,b)||b<a)return "--";
    auto seconds=b-a;
    if(seconds>=3600)return std::to_string(seconds/3600)+"h "+std::to_string((seconds/60)%60)+"m";
    if(seconds>=60)return std::to_string(seconds/60)+"m "+std::to_string(seconds%60)+"s";
    return std::to_string(seconds)+"s";
}
std::string workflow_elapsed(const WorkflowRun& r){return completed_elapsed(r.status,r.started,r.updated);}
}
