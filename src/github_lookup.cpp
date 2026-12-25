#include "github_lookup.hpp"
#include <cstdio>
#include <cstdint>
#include <utility>
namespace devops {
namespace {
bool alnum(char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');}
std::string lower(std::string s){for(char& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
struct Json {
    const std::string& s; size_t p=0;
    void ws(){while(p<s.size()&&(s[p]==' '||s[p]=='\t'||s[p]=='\r'||s[p]=='\n'))++p;}
    bool token(char c){ws();if(p==s.size()||s[p]!=c)return false;++p;return true;}
    bool literal(const char* v){ws();std::string t(v);if(s.compare(p,t.size(),t)!=0)return false;p+=t.size();return true;}
    bool string(std::string& out){
        out.clear();if(!token('"'))return false;
        while(p<s.size()){
            char c=s[p++];if(c=='"')return true;
            if(static_cast<unsigned char>(c)<32)return false;
            if(c=='\\'){
                if(p==s.size())return false;
                c=s[p++];
                if(c=='u'){
                    unsigned cp=0;
                    for(int i=0;i<4;++i){
                        if(p==s.size())return false;
                        char h=s[p++];unsigned n=h>='0'&&h<='9'?h-'0':h>='a'&&h<='f'?h-'a'+10:h>='A'&&h<='F'?h-'A'+10:16;
                        if(n==16)return false;
                        cp=cp*16+n;
                    }
                    c=cp>=32&&cp<=126?char(cp):'?';
                }else if(c=='n'||c=='r'||c=='t'||c=='b'||c=='f')c=' ';
                else if(c!='"'&&c!='\\'&&c!='/')return false;
            }
            if(out.size()<1024)out+=c;
        }
        return false;
    }
    bool number(std::string& out){
        ws();size_t begin=p;
        if(p<s.size()&&s[p]=='-')++p;
        if(p==s.size()||s[p]<'0'||s[p]>'9')return false;
        if(s[p]=='0')++p;else while(p<s.size()&&s[p]>='0'&&s[p]<='9')++p;
        auto digits=[&](){size_t b=p;while(p<s.size()&&s[p]>='0'&&s[p]<='9')++p;return p>b;};
        if(p<s.size()&&s[p]=='.'){++p;if(!digits())return false;}
        if(p<s.size()&&(s[p]=='e'||s[p]=='E')){++p;if(p<s.size()&&(s[p]=='+'||s[p]=='-'))++p;if(!digits())return false;}
        out=s.substr(begin,p-begin);return true;
    }
    bool skip(unsigned depth=0){
        ws();if(depth>32||p==s.size())return false;std::string v;
        if(s[p]=='"')return string(v);
        if(s[p]=='{'||s[p]=='['){
            bool obj=s[p++]=='{';char end=obj?'}':']';
            if(token(end))return true;
            do{if(obj&&(!string(v)||!token(':')))return false;if(!skip(depth+1))return false;if(token(end))return true;}while(token(','));
            return false;
        }
        return literal("null")||literal("true")||literal("false")||number(v);
    }
};
}
bool valid_repo_target(const std::string& s){
    auto slash=s.find('/');
    if(slash==std::string::npos||slash==0||slash>39||s.size()-slash-1<1||s.size()-slash-1>100)return false;
    for(size_t i=0;i<s.size();++i){
        if(i==slash)continue;
        if(!alnum(s[i])&&s[i]!='-'&&(i<slash||(s[i]!='_'&&s[i]!='.')))return false;
    }
    return alnum(s.front())&&alnum(s[slash-1])&&s.substr(slash+1)!="."&&s.substr(slash+1)!="..";
}
bool parse_repo(const std::string& body,const std::string& target,RepositoryInfo& out,bool allow_private){
    if(body.size()>131072||!valid_repo_target(target))return false;
    Json j{body};RepositoryInfo r;unsigned seen=0;bool public_repo=false;
    if(!j.token('{'))return false;
    do{
        std::string key;if(!j.string(key)||!j.token(':'))return false;
        std::string* fields[]={&r.name,&r.description,&r.branch,&r.language,&r.stars,&r.forks,&r.issues};
        const char* names[]={"full_name","description","default_branch","language","stargazers_count","forks_count","open_issues_count","private"};
        unsigned i=0;while(i<8&&key!=names[i])++i;
        if(i==8){if(!j.skip())return false;continue;}
        if(seen&(1u<<i))return false;
        seen|=1u<<i;
        if(i==7){if(j.literal("false"))public_repo=true;else if(!j.literal("true"))return false;}
        else if(i<4){if((i==1||i==3)&&j.literal("null"))*fields[i]="";else if(!j.string(*fields[i]))return false;}
        else {if(!j.number(*fields[i])||fields[i]->empty()||fields[i]->size()>15||fields[i]->find_first_not_of("0123456789")!=std::string::npos)return false;}
    }while(j.token(','));
    if(!j.token('}'))return false;
    j.ws();if(j.p!=body.size()||seen!=255||(!public_repo&&!allow_private)||lower(r.name)!=lower(target)||r.branch.empty())return false;
    out=std::move(r);return true;
}
namespace {
bool unsigned_number(Json& j,std::string& value){
    return j.number(value)&&!value.empty()&&value.size()<=15&&value.find_first_not_of("0123456789")==std::string::npos;
}
bool repo_identity(Json& j,const std::string& target,bool allow_private){
    if(!j.token('{'))return false;
    bool name=false,privacy=false,matched=false,is_public=false;
    do{
        std::string key;if(!j.string(key)||!j.token(':'))return false;
        if(key=="full_name"){
            std::string value;if(name||!j.string(value))return false;
            name=true;matched=lower(value)==lower(target);
        }else if(key=="private"){
            if(privacy)return false;
            privacy=true;if(j.literal("false"))is_public=true;else if(!j.literal("true"))return false;
        }else if(!j.skip())return false;
    }while(j.token(','));
    return j.token('}')&&name&&privacy&&matched&&(is_public||allow_private);
}
bool read_run(Json& j,const std::string& target,WorkflowRun& r,bool allow_private){
    if(!j.token('{'))return false;
    unsigned seen=0;
    do{
        std::string key;if(!j.string(key)||!j.token(':'))return false;
        const char* names[]={"name","head_branch","run_number","event","status","conclusion","run_started_at","updated_at","repository","id"};
        std::string* fields[]={&r.name,&r.branch,&r.number,&r.event,&r.status,&r.conclusion,&r.started,&r.updated};
        unsigned n=0;while(n<10&&key!=names[n])++n;
        if(n==10){if(!j.skip())return false;continue;}
        if(seen&(1u<<n))return false;
        seen|=1u<<n;
        if(n==8){if(!repo_identity(j,target,allow_private))return false;}
        else if(n==9){if(!unsigned_number(j,r.id)||!valid_run_id(r.id))return false;}
        else if(n==2){if(!unsigned_number(j,*fields[n]))return false;}
        else if((n==0||n==1||n==5||n==6||n==7)&&j.literal("null"))fields[n]->clear();
        else if(!j.string(*fields[n]))return false;
    }while(j.token(','));
    constexpr unsigned required=(1u<<2)|(1u<<3)|(1u<<4)|(1u<<5)|(1u<<8)|(1u<<9);
    return j.token('}')&&(seen&required)==required&&!r.event.empty()&&!r.status.empty()&&r.number!="0";
}

}
bool parse_workflows(const std::string& body,const std::string& target,WorkflowRuns& out,bool allow_private){
    if(body.size()>github_actions_body_limit||!valid_repo_target(target))return false;
    Json j{body};WorkflowRuns runs;bool count=false,items=false;
    if(!j.token('{'))return false;
    do{
        std::string key;if(!j.string(key)||!j.token(':'))return false;
        if(key=="total_count"){
            if(count||!unsigned_number(j,runs.total))return false;
            count=true;
        }else if(key=="workflow_runs"){
            if(items||!j.token('['))return false;
            items=true;
            if(!j.token(']')){
                do{
                    WorkflowRun r;
                    if(runs.items.size()>=github_run_limit||!read_run(j,target,r,allow_private))return false;
                    runs.items.push_back(std::move(r));
                }while(j.token(','));
                if(!j.token(']'))return false;
            }
        }else if(!j.skip())return false;
    }while(j.token(','));
    if(!j.token('}'))return false;
    j.ws();
    if(j.p!=body.size()||!count||!items||std::stoull(runs.total)<runs.items.size())return false;
    out=std::move(runs);return true;
}
bool valid_run_id(const std::string& id){
    return !id.empty()&&id.size()<=15&&id[0]!='0'&&id.find_first_not_of("0123456789")==std::string::npos;
}
namespace {
bool read_step(Json& j,WorkflowStep& step){
    if(!j.token('{'))return false;
    unsigned seen=0;
    do{
        std::string key;if(!j.string(key)||!j.token(':'))return false;
        const char* names[]={"name","number","status","conclusion","started_at","completed_at"};
        std::string* fields[]={&step.name,&step.number,&step.status,&step.conclusion,&step.started,&step.completed};
        unsigned n=0;while(n<6&&key!=names[n])++n;
        if(n==6){if(!j.skip())return false;continue;}
        if(seen&(1u<<n))return false;
        seen|=1u<<n;
        if(n==1){if(!unsigned_number(j,step.number)||!valid_run_id(step.number))return false;}
        else if(n>=3&&j.literal("null"))fields[n]->clear();
        else if(!j.string(*fields[n]))return false;
    }while(j.token(','));
    return j.token('}')&&(seen&15)==15&&!step.name.empty()&&!step.status.empty();
}
bool read_job(Json& j,const std::string& expected,WorkflowJob& job){
    if(!j.token('{'))return false;
    unsigned seen=0;
    do{
        std::string key;if(!j.string(key)||!j.token(':'))return false;
        const char* names[]={"name","status","conclusion","started_at","completed_at","run_id","steps"};
        std::string* fields[]={&job.name,&job.status,&job.conclusion,&job.started,&job.completed};
        unsigned n=0;while(n<7&&key!=names[n])++n;
        if(n==7){if(!j.skip())return false;continue;}
        if(seen&(1u<<n))return false;
        seen|=1u<<n;
        if(n==5){std::string id;if(!unsigned_number(j,id)||id!=expected)return false;}
        else if(n==6){
            if(j.literal("null"))continue;
            if(!j.token('['))return false;
            if(!j.token(']')){
                do{
                    WorkflowStep step;
                    if(job.steps.size()>=github_step_limit||!read_step(j,step))return false;
                    job.steps.push_back(std::move(step));
                }while(j.token(','));
                if(!j.token(']'))return false;
            }
        }else if(n>=2&&j.literal("null"))fields[n]->clear();
        else if(!j.string(*fields[n]))return false;
    }while(j.token(','));
    return j.token('}')&&(seen&39)==39&&!job.name.empty()&&!job.status.empty();
}
}
bool parse_jobs(const std::string& body,const std::string& run_id,WorkflowJobs& out){
    if(body.size()>github_actions_body_limit||!valid_run_id(run_id))return false;
    Json j{body};WorkflowJobs jobs;bool count=false,items=false;
    if(!j.token('{'))return false;
    do{
        std::string key;if(!j.string(key)||!j.token(':'))return false;
        if(key=="total_count"){
            if(count||!unsigned_number(j,jobs.total))return false;
            count=true;
        }else if(key=="jobs"){
            if(items||!j.token('['))return false;
            items=true;
            if(!j.token(']')){
                do{
                    WorkflowJob job;
                    if(jobs.items.size()>=github_job_limit||!read_job(j,run_id,job))return false;
                    jobs.items.push_back(std::move(job));
                }while(j.token(','));
                if(!j.token(']'))return false;
            }
        }else if(!j.skip())return false;
    }while(j.token(','));
    if(!j.token('}'))return false;
    j.ws();
    if(j.p!=body.size()||!count||!items||std::stoull(jobs.total)<jobs.items.size())return false;
    out=std::move(jobs);return true;
}
void GitHubLookup::reset(){
    if(attached_)curl_multi_remove_handle(multi_,easy_);
    attached_=false;
    if(easy_)curl_easy_cleanup(easy_);
    if(multi_)curl_multi_cleanup(multi_);
    if(headers_)curl_slist_free_all(headers_);
    easy_=nullptr;multi_=nullptr;headers_=nullptr;
    if(!body_.empty())wipe_bytes(body_.data(),body_.size());
    body_.clear();target_.clear();run_id_.clear();state_.busy=false;authenticated_=false;
}
void GitHubLookup::fail(const std::string& msg){state_.message=msg;reset();}
size_t GitHubLookup::receive(char* data,size_t size,size_t count,void* self){
    auto* lookup=static_cast<GitHubLookup*>(self);
    auto& body=lookup->body_;
    const size_t limit=lookup->view_!=GitHubView::Repository?github_actions_body_limit:131072;
    if(size&&count>(limit-body.size())/size)return 0;
    body.append(data,size*count);return size*count;
}
void GitHubLookup::start(const std::string& target,const char* ca,GitHubView view,const std::string& run_id,const GitHubSession* session){
    if(active())return;
    state_={};view_=view;
    if(!valid_repo_target(target)){fail("Enter a valid owner/repository identifier.");return;}
    if(view==GitHubView::Jobs&&!valid_run_id(run_id)){fail("Invalid workflow run identifier.");return;}
    const char* bearer=nullptr;
    if(session&&session->active()){
        bearer=session->bearer_for(target);
        if(!bearer){fail("Session belongs to a different repository.");return;}
    }
    FILE* f=ca?std::fopen(ca,"rb"):nullptr;
    if(!f){fail("CA bundle unavailable. No request sent.");return;}
    bool nonempty=std::fgetc(f)!=EOF;std::fclose(f);
    const auto* info=curl_version_info(CURLVERSION_NOW);
    if(!nonempty||!info||!(info->features&CURL_VERSION_SSL)||!(info->features&CURL_VERSION_ASYNCHDNS)){fail("Verified HTTPS with async DNS is required.");return;}
    easy_=curl_easy_init();multi_=curl_multi_init();
    if(!easy_||!multi_){fail("Cannot initialize HTTPS.");return;}
    headers_=curl_slist_append(nullptr,"Accept: application/vnd.github+json");
    if(!headers_){fail("Cannot initialize headers.");return;}
    auto* h=curl_slist_append(headers_,"X-GitHub-Api-Version: 2022-11-28");
    if(!h){fail("Cannot initialize headers.");return;}headers_=h;
    target_=target;std::string url="https://api.github.com/repos/"+target;
    if(view_==GitHubView::Actions)url+="/actions/runs?per_page=5&page=1";
    if(view_==GitHubView::Jobs){run_id_=run_id;url+="/actions/runs/"+run_id_+"/jobs?filter=latest&per_page=5&page=1";}
    CURLcode rc=CURLE_OK;
    auto opt=[&](CURLoption k,auto v){if(rc==CURLE_OK)rc=curl_easy_setopt(easy_,k,v);};
    opt(CURLOPT_URL,url.c_str());opt(CURLOPT_HTTPGET,1L);
    opt(CURLOPT_USERAGENT,"DevOpsNX2/0.1.6");opt(CURLOPT_HTTPHEADER,headers_);
    if(bearer){opt(CURLOPT_HTTPAUTH,long(CURLAUTH_BEARER));opt(CURLOPT_XOAUTH2_BEARER,bearer);}
    opt(CURLOPT_VERBOSE,0L);
    opt(CURLOPT_SSL_VERIFYPEER,1L);opt(CURLOPT_SSL_VERIFYHOST,2L);opt(CURLOPT_SSLVERSION,CURL_SSLVERSION_TLSv1_2);
    opt(CURLOPT_CAINFO,ca);opt(CURLOPT_FOLLOWLOCATION,0L);opt(CURLOPT_PROXY,"");opt(CURLOPT_NETRC,long(CURL_NETRC_IGNORED));
    opt(CURLOPT_CONNECTTIMEOUT_MS,5000L);opt(CURLOPT_TIMEOUT_MS,10000L);opt(CURLOPT_NOSIGNAL,1L);
    opt(CURLOPT_WRITEFUNCTION,receive);opt(CURLOPT_WRITEDATA,this);
    if(rc!=CURLE_OK||curl_multi_add_handle(multi_,easy_)!=CURLM_OK){fail("HTTPS configuration failed.");return;}
    attached_=true;authenticated_=bearer!=nullptr;state_.busy=true;state_.message=view_==GitHubView::Jobs?"Requesting workflow jobs...":view_==GitHubView::Actions?"Requesting workflow runs...":"Requesting repository metadata...";
}
void GitHubLookup::tick(){
    if(!active())return;
    int running=0;auto rc=curl_multi_perform(multi_,&running);
    if(rc==CURLM_CALL_MULTI_PERFORM)return;
    if(rc!=CURLM_OK){fail("HTTPS event loop failed.");return;}
    int pending=0;
    while(auto* msg=curl_multi_info_read(multi_,&pending)){
        if(msg->msg!=CURLMSG_DONE)continue;
        curl_easy_getinfo(easy_,CURLINFO_RESPONSE_CODE,&state_.status);
        if(msg->data.result!=CURLE_OK){fail(std::string("HTTPS failed: ")+curl_easy_strerror(msg->data.result));return;}
        if(state_.status!=200){fail(state_.status==401?"Authentication rejected. Remove or replace token.":state_.status==404?"Resource not found or not permitted.":state_.status==403||state_.status==429?"Access denied or API rate limit.":"Unexpected HTTP response.");return;}
        if(view_==GitHubView::Jobs){
            if(!parse_jobs(body_,run_id_,state_.jobs)){fail("Unexpected workflow job metadata.");return;}
            state_.message="Jobs received over verified HTTPS.";
        }else if(view_==GitHubView::Actions){
            if(!parse_workflows(body_,target_,state_.workflows,authenticated_)){fail("Unexpected workflow run metadata.");return;}
            state_.message="Workflow runs received over verified HTTPS.";
        }else{
            if(!parse_repo(body_,target_,state_.repo,authenticated_)){fail("Unexpected repository metadata.");return;}
            state_.message="Metadata received over verified HTTPS.";
        }
        state_.complete=true;reset();return;
    }
    if(!running)fail("HTTPS ended without a response.");
}
void GitHubLookup::cancel(){if(active())fail("Request cancelled.");}
}
