#include <switch.h>
#include <SDL2/SDL.h>
#include <curl/curl.h>
#include "core.hpp"
#include "catalog.hpp"
#include "diagnostics.hpp"
#include "ui.hpp"
#include "profiles.hpp"
#include "ssh_probe.hpp"
#include "github_lookup.hpp"
#include "cluster_review.hpp"
#include "cluster_login.hpp"
#include <algorithm>
#include <deque>
#include <cstdio>
#include <string>
#include <utility>

namespace {
using namespace devops;
SDL_Renderer* renderer=nullptr;
SDL_Texture* texture=nullptr;
Canvas canvas;
std::deque<Entry> loglines;
int scroll=0;
void present() {
    SDL_UpdateTexture(texture,nullptr,canvas.pixels.data(),W*sizeof(uint32_t));
    SDL_RenderClear(renderer);
    SDL_RenderCopy(renderer,texture,nullptr,nullptr);
    SDL_RenderPresent(renderer);
}
void add(std::string text,unsigned c=ink) {
    for(char& ch:text) if(static_cast<unsigned char>(ch)<32 || static_cast<unsigned char>(ch)>126) ch='?';
    do {
        loglines.push_back({text.substr(0,terminal_columns),c});
        if(text.size()<=terminal_columns) break;
        text.erase(0,terminal_columns);
    } while(true);
    while(loglines.size()>160) loglines.pop_front();
    scroll=0;
}
bool keyboard(std::string& value,const char* heading="DevOpsNX2 command (no secrets)",int maximum=200) {
    SwkbdConfig kbd;
    Result rc=swkbdCreate(&kbd,0);
    if(R_FAILED(rc)) { add("Keyboard unavailable. Use L/R and A."); return false; }
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetStringLenMax(&kbd,maximum);
    swkbdConfigSetReturnButtonFlag(&kbd,0);
    swkbdConfigSetHeaderText(&kbd,heading);
    char buffer[801]{};
    rc=swkbdShow(&kbd,buffer,sizeof(buffer));
    swkbdClose(&kbd);
    if(R_FAILED(rc)) { add("Keyboard closed or unavailable."); return false; }
    value=buffer;
    return true;
}
// Dedicated password preset: input never enters std::string, terminal history or logs.
bool read_github_token(GitHubSession& session,const std::string& target){
    SwkbdConfig kbd;
    Result rc=swkbdCreate(&kbd,0);
    if(R_FAILED(rc))return false;
    swkbdConfigMakePresetPassword(&kbd);
    swkbdConfigSetPasswordFlag(&kbd,1);
    swkbdConfigSetStringLenMax(&kbd,GitHubSession::max_token);
    swkbdConfigSetHeaderText(&kbd,"Fine-grained GitHub token (RAM only)");
    char buffer[801]{};
    rc=swkbdShow(&kbd,buffer,sizeof(buffer));
    swkbdClose(&kbd);
    size_t size=0;while(size<sizeof(buffer)&&buffer[size])++size;
    const bool accepted=R_SUCCEEDED(rc)&&session.assign(target,buffer,size);
    wipe_bytes(buffer,sizeof(buffer));
    return accepted;
}

bool read_cluster_token(ClusterReview& review){
    SwkbdConfig kbd;
    Result rc=swkbdCreate(&kbd,0);
    if(R_FAILED(rc))return false;
    swkbdConfigMakePresetPassword(&kbd);
    swkbdConfigSetPasswordFlag(&kbd,1);
    swkbdConfigSetStringLenMax(&kbd,1024);
    swkbdConfigSetHeaderText(&kbd,"Cluster access token (RAM only)");
    char buffer[4097]{};
    rc=swkbdShow(&kbd,buffer,sizeof(buffer));
    swkbdClose(&kbd);
    size_t size=0;while(size<sizeof(buffer)&&buffer[size])++size;
    const bool accepted=R_SUCCEEDED(rc)&&review.set_token(buffer,size);
    wipe_bytes(buffer,sizeof(buffer));
    return accepted;
}

bool read_cluster_password(ClusterLogin& login,const char* ca){
    SwkbdConfig kbd;
    Result rc=swkbdCreate(&kbd,0);
    if(R_FAILED(rc))return false;
    swkbdConfigMakePresetPassword(&kbd);
    swkbdConfigSetPasswordFlag(&kbd,1);
    swkbdConfigSetStringLenMax(&kbd,256);
    swkbdConfigSetHeaderText(&kbd,"OpenShift password (trusted OAuth origin)");
    char buffer[1025]{};
    rc=swkbdShow(&kbd,buffer,sizeof(buffer));swkbdClose(&kbd);
    size_t n=0;while(n<sizeof(buffer)&&buffer[n])++n;
    if(R_SUCCEEDED(rc)&&n<sizeof(buffer))login.password_submit(buffer,n,ca);
    wipe_bytes(buffer,sizeof(buffer));
    return R_SUCCEEDED(rc);
}

}
int main() {
    Result sockets=socketInitializeDefault();
    bool network=R_SUCCEEDED(sockets);
    bool romfs=R_SUCCEEDED(romfsInit());
    bool curl_ok=network && curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK;
    if(SDL_Init(SDL_INIT_VIDEO)<0) {
        consoleInit(nullptr);
        printf("DevOpsNX2: SDL initialization failed: %s\nPress + to exit.\n", SDL_GetError());
        PadState p; padConfigureInput(1,HidNpadStyleSet_NpadStandard); padInitializeDefault(&p);
        while(appletMainLoop()) { padUpdate(&p); if(padGetButtonsDown(&p)&HidNpadButton_Plus) break; consoleUpdate(nullptr); }
        consoleExit(nullptr); if(curl_ok) curl_global_cleanup(); if(romfs) romfsExit(); if(network) socketExit(); return 1;
    }
    SDL_Window* window=SDL_CreateWindow("DevOpsNX2",0,0,W,H,0);
    if(window) renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer && window) renderer=SDL_CreateRenderer(window,-1,0);
    if(!renderer) { if(window) SDL_DestroyWindow(window); SDL_Quit(); if(curl_ok) curl_global_cleanup(); if(romfs) romfsExit(); if(network) socketExit(); return 1; }
    SDL_RenderSetLogicalSize(renderer,W,H);
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,W,H);
    if(!texture) { SDL_DestroyRenderer(renderer); SDL_DestroyWindow(window); SDL_Quit(); if(curl_ok) curl_global_cleanup(); if(romfs) romfsExit(); if(network) socketExit(); return 1; }
    PadState pad; padConfigureInput(1,HidNpadStyleSet_NpadStandard); padInitializeDefault(&pad);
    add("DevOpsNX2 0.3.1",green);
    add("Native Switch 2 DevOps workspace");
    add(network?"Socket service initialized.":"Socket service unavailable.");
    add(romfs?"ROMFS initialized.":"ROMFS unavailable; TLS will fail closed.");
    add("Type help or select a command with L/R.");
    size_t selected=0; bool running=true;
    CommandPalette palette; bool palette_screen=false;
    bool dashboard_screen=true,return_home=false,diagnostics_screen=false;
    std::string local_ip="Not checked (Y to refresh)";
    int dashboard_selected=0;
    devops::TlsProbe probe;
    SshProbe ssh;
    GitHubLookup github,job_lookup;
    GitHubSession github_session;
    std::string auth_notice;
    bool jobs_screen=false;
    size_t job_selected=0,step_selected=0;
    bool github_screen=false,cluster_screen=false;
    ClusterBrowser cluster;
    ClusterReview cluster_review;
    ClusterLogin cluster_login;
    bool login_screen=false,login_id_token=true,live_screen=false,detail_screen=false;
    LiveQuery live_query;std::string live_filter;size_t live_selected=0,detail_offset=0;
    AccessQuery access_query;
    bool review_screen=false;
    std::string cluster_notice;
    auto open_cluster=[&](){
        if(probe.active()){add("Cancel or finish HTTPS before opening clusters.",muted);return;}
        return_home=dashboard_screen;dashboard_screen=false;cluster_screen=true;
        cluster.replace(demo_cluster());cluster_notice="Fictional data / no network";
        review_screen=false;cluster_review.clear();cluster_login.clear();login_screen=false;live_screen=false;detail_screen=false;
    };
    std::string repo_target;
    GitHubView github_view=GitHubView::Repository;
    size_t workflow_selected=0;RunFilter workflow_filter=RunFilter::All;
    auto open_github=[&](GitHubView view=GitHubView::Repository){
        if(probe.active()) {add("Cancel or finish HTTPS before opening GitHub.",muted);return;}
        return_home=dashboard_screen;dashboard_screen=false;github_screen=true;
        github_view=view;github.clear();workflow_selected=0;workflow_filter=RunFilter::All;jobs_screen=false;job_lookup.clear();github_session.clear();auth_notice.clear();
    };
    bool ssh_screen=false;
    int ssh_field=0;
    std::string ssh_ip,ssh_pin;
    Lines ssh_result;
#ifdef DEVOPS_HAVE_SSH2
    const bool ssh_available=network;
#else
    const bool ssh_available=false;
#endif
    auto open_ssh=[&]() {
        if(probe.active()) { add("Cancel or finish HTTPS before opening SSH.",muted); return; }
        return_home=dashboard_screen; dashboard_screen=false;
        ssh.clear_result(); ssh_screen=true; ssh_field=0; ssh_result=ssh_runtime();
    };
    const std::string profile_path="sdmc:/switch/DevOpsNX2/profiles.tsv";
    ProfileStore profiles;
    std::string notice,active;
    profiles.load(profile_path,notice);
    if(!notice.empty()) add(notice,muted);
    bool cloud_screen=false,cloud_connection_screen=false,azure_check_screen=false;
    ClusterLogin azure_check;
    std::string azure_subscription,azure_group;
    CloudConnection cloud_config;CloudEndpoint cloud_target=CloudEndpoint::Identity;
    TlsProbe cloud_probe;CloudPreflightResults cloud_results;
    std::string cloud_connection_notice;
    CloudBrowser cloud;
    std::string cloud_notice;
    auto cloud_profile=[&]()->const Profile*{
        for(const auto& p:profiles.items())if(p.name==active&&(p.service=="AWS"||p.service=="Azure"))return &p;
        return nullptr;
    };
    auto open_cloud=[&](){
        if(probe.active()){add("Cancel or finish HTTPS before opening cloud inventory.",muted);return;}
        return_home=dashboard_screen;dashboard_screen=false;cloud_screen=true;cloud_connection_screen=false;azure_check_screen=false;azure_check.clear();cloud_config={};cloud_probe.clear_result();cloud_results.clear();
        const auto* p=cloud_profile();cloud.replace(demo_cloud(p&&p->service=="Azure"?CloudProvider::Azure:CloudProvider::AWS));
        cloud_notice="Fictional demo / no network";
    };
    bool profile_screen=false,editing=false,deleting=false,catalog_screen=false,environment_screen=false,environment_delete=false;
    size_t environment_selected=0;
    size_t catalog_group=0,catalog_selected=0;
    auto open_catalog=[&]() {
        if(probe.active()) { add("Cancel or finish HTTPS before opening the catalog.",muted); return; }
        return_home=dashboard_screen; dashboard_screen=false;
        catalog_screen=true; catalog_selected=0;
        for(const auto& p:profiles.items()) if(p.name==active)
            for(size_t i=0;i<command_catalog().size();++i) if(command_catalog()[i].name==p.service) catalog_group=i;
    };
    ProfileBrowser profile_browser;
    size_t edit_index=0,delete_index=0;
    int field=0;
    Profile draft;
    auto save_profiles=[&](const ProfileStore& next) {
        if(!next.save(profile_path,notice)) return false;
        profiles=next; notice="Saved locally."; return true;
    };
    auto open_profiles=[&]() {
        if(probe.active()) { add("Cancel or finish HTTPS before opening profiles.",muted); return; }
        return_home=dashboard_screen; dashboard_screen=false;
        profile_screen=true; editing=false; deleting=false; environment_screen=false; environment_delete=false; profile_browser.clamp(profiles);
    };
    auto cycle=[&](int direction) {
        if(field==1){
            auto it=std::find(services.begin(),services.end(),draft.service);
            size_t index=it==services.end()?0:size_t(it-services.begin());
            draft.service=services[(index+services.size()+(direction>0?1:services.size()-1))%services.size()];
            draft.port=0;draft.cloud_region.clear();draft.cloud_tenant.clear();draft.cloud_client.clear();
        }else if(field==2){
            const auto& envs=profiles.environments();size_t index=0;
            for(size_t i=0;i<envs.size();++i)if(envs[i].id==draft.environment)index=i;
            draft.environment=envs[(index+envs.size()+(direction>0?1:envs.size()-1))%envs.size()].id;
        }
    };
    auto open_diagnostics=[&]() {
        return_home=dashboard_screen; dashboard_screen=false; diagnostics_screen=true;
    };
    auto start_tls=[&](Lines& lines,bool sync) {
        if(curl_ok&&romfs) probe.start("romfs:/ca-bundle.pem",lines,sync);
        else { probe.unavailable("Socket, curl or ROMFS initialization failed."); lines={probe.snapshot().message}; }
    };
    auto run=[&](const std::string& cmd) {
        auto reply=devops::dispatch(cmd);
        // Only canonical allowlisted commands may enter the terminal echo or history.
        const auto canonical=canonical_command(cmd);
        if(!canonical.empty()) { add("nx2> "+canonical,green); palette.remember(canonical); }
        else add("nx2> [command submitted]",green);
        if(reply.action==devops::Action::Clear) { loglines.clear(); scroll=0; }
        if(reply.action==devops::Action::Exit) running=false;
        if(reply.action==devops::Action::Diagnostics) open_diagnostics();
        if(reply.action==devops::Action::Profiles) open_profiles();
        if(reply.action==devops::Action::Catalog) open_catalog();
        if(reply.action==devops::Action::GitHub) open_github();
        if(reply.action==devops::Action::Actions) open_github(GitHubView::Actions);
        if(reply.action==devops::Action::Cluster) open_cluster();
        if(reply.action==devops::Action::Cloud) open_cloud();
        if(reply.action==devops::Action::SSHCheck) open_ssh();
        if(reply.action==devops::Action::SSHStatus) reply.lines=ssh_runtime();
        if(reply.action==devops::Action::Network) reply.lines=network?devops::network_status():devops::Lines{"Socket initialization failed."};
        if(reply.action==devops::Action::Status) {
            reply.lines={network?"Socket initialization: OK":"Socket initialization: failed",
                         romfs?"ROMFS: OK":"ROMFS: unavailable"};
            if(curl_ok) { auto detail=devops::runtime_status(); reply.lines.insert(reply.lines.end(),detail.begin(),detail.end()); }
            else reply.lines.push_back("curl initialization: failed or unavailable");
        }
        if(reply.action==devops::Action::TLS || reply.action==devops::Action::TLSSync) {
            start_tls(reply.lines,reply.action==devops::Action::TLSSync);
        }
        for(const auto& line:reply.lines) add(line);
    };
    auto draw_git=[&]() {
        const std::string access=auth_notice.empty()?(github_session.active()?"Token loaded / RAM only":"Public / no token"):auth_notice;
        const auto visible=visible_run_indices(github.state(),workflow_filter);
        if(jobs_screen&&workflow_selected<visible.size())draw_jobs(canvas,repo_target,github.state().workflows.items[visible[workflow_selected]],job_lookup.state(),job_selected,step_selected,access);
        else if(github_view==GitHubView::Actions)draw_actions(canvas,repo_target,github.state(),workflow_selected,access,workflow_filter);
        else draw_github(canvas,repo_target,github.state(),access);
    };
    auto draw_base=[&]() {
        if(dashboard_screen) {
            DashboardState state;
            state.socket_ready=network; state.https_ready=curl_ok&&romfs;
            state.ssh_ready=ssh_available; state.profiles=profiles.items().size();
            state.profile_writable=profiles.writable();
            for(const auto& p:profiles.items()) if(p.name==active) {
                state.active_profile=p.name; state.service=p.service; state.environment=profiles.environment_name(p.environment);
                const auto* env=profiles.environment(p.environment);state.critical=env&&env->critical;
            }
            draw_dashboard(canvas,dashboard_selected,state);
        } else {
            std::string context=active.empty()?"":"PROFILE: "+active;
            for(const auto& p:profiles.items())if(p.name==active){
                const auto* env=profiles.environment(p.environment);
                if(env&&env->critical)context="CRITICAL / "+context;
            }
            draw_terminal(canvas,selected,probe.active()?probe.phase():(network?"SOCKET READY":"OFFLINE"),loglines,scroll,context);
        }
    };
    auto open_tool=[&](int tool) {
        if(tool==0) open_diagnostics();
        else if(tool==1) dashboard_screen=false;
        else if(tool==2) open_profiles();
        else if(tool==3) open_catalog();
        else if(tool==4) open_ssh();
        else if(tool==5) open_github();
        else if(tool==6) open_cluster();
        else if(tool==7) open_cloud();
    };
    while(running && appletMainLoop()) {
        int touch_nav=-1,touch_card=-1,touch_filter=-1,touch_row=-1;
        SDL_Event e;
        while(SDL_PollEvent(&e)) {
            if(e.type==SDL_QUIT) running=false;
            if(e.type==SDL_FINGERDOWN) {
                int x=int(e.tfinger.x*W),y=int(e.tfinger.y*H);
                touch_nav=nav_at(x,y);
                touch_card=dashboard_screen?dashboard_at(x,y):-1;
                touch_filter=profile_screen&&!editing&&!deleting&&!environment_screen?profile_filter_at(x,y):-1;
                touch_row=profile_screen&&!editing&&!deleting&&!environment_screen?profile_row_at(x,y):-1;
            }
        }
        padUpdate(&pad); auto buttons=padGetButtonsDown(&pad);
        if(buttons&HidNpadButton_Plus) break;
        if(!running) break;
        const int current=dashboard_screen?0:diagnostics_screen?1:profile_screen?3:catalog_screen?4:ssh_screen?5:github_screen?6:cluster_screen?7:cloud_screen?8:2;
        if(touch_nav>=0 && touch_nav!=current && !editing && !deleting && !environment_screen && !probe.active() && !ssh.active() && !github.active() && !job_lookup.active() && !cluster_review.active() && !cluster_login.busy() && !azure_check.busy() && !cloud_probe.active()) {
            if(ssh_screen) { ssh_ip.clear(); ssh_pin.clear(); ssh_result.clear(); ssh.clear_result(); }
            if(github_screen){github.clear();repo_target.clear();jobs_screen=false;job_lookup.clear();github_session.clear();auth_notice.clear();}
            if(cluster_screen){cluster.replace({});cluster_notice.clear();cluster_review.clear();cluster_login.clear();login_screen=false;live_screen=false;detail_screen=false;review_screen=false;}
            if(cloud_screen){cloud.replace({});cloud_notice.clear();cloud_config={};cloud_connection_screen=false;azure_check_screen=false;azure_check.clear();cloud_probe.clear_result();cloud_results.clear();}
            profile_screen=catalog_screen=ssh_screen=diagnostics_screen=palette_screen=github_screen=cluster_screen=cloud_screen=false;
            if(touch_nav==0) dashboard_screen=true;
            else open_tool(touch_nav-1);
            buttons=0; // A simultaneous controller input must not act in the new screen.
        }
        if(dashboard_screen) {
            int dx=(buttons&HidNpadButton_Right?1:0)-(buttons&HidNpadButton_Left?1:0);
            int dy=(buttons&HidNpadButton_Down?1:0)-(buttons&HidNpadButton_Up?1:0);
            dashboard_selected=dashboard_move(dashboard_selected,dx,dy);
            if(touch_card>=0) { dashboard_selected=touch_card; open_tool(dashboard_selected); }
            else if(buttons&HidNpadButton_A) open_tool(dashboard_selected);
            else if(buttons&HidNpadButton_X) open_github();
            else if(buttons&HidNpadButton_Y) open_cluster();
            if(dashboard_screen) { draw_base(); present(); }
            SDL_Delay(16); continue;
        }
        if(cloud_screen){
            if(azure_check_screen){
                const char* ca=curl_ok&&romfs?"romfs:/ca-bundle.pem":nullptr;
                if(buttons&HidNpadButton_B){
                    azure_check.clear();azure_check_screen=false;
                }else if(azure_check.busy())azure_check.tick_azure_check();
                else if(azure_check.view().phase==LoginPhase::Ready){
                    azure_check.tick_azure_check();
                    if(azure_check.view().phase==LoginPhase::Ready){
                        if(buttons&HidNpadButton_X){std::string value;if(keyboard(value,"Authorized subscription GUID",36)){azure_subscription=value;azure_check.azure_reset_results();}}
                        else if(buttons&HidNpadButton_Y){std::string value;if(keyboard(value,"Authorized resource group name",90)){azure_group=value;azure_check.azure_reset_results();}}
                        else if(buttons&HidNpadButton_Up)azure_check.azure_move(-1);
                        else if(buttons&HidNpadButton_Down)azure_check.azure_move(1);
                        else if(buttons&HidNpadButton_A)azure_check.azure_read_group(azure_subscription,azure_group,ca);
                    }
                }
                else if(buttons&HidNpadButton_A){
                    if(azure_check.view().phase==LoginPhase::DeviceWaiting)azure_check.device_poll(ca);
                    else azure_check.azure_check_start(cloud_config,ca);
                }else azure_check.tick_azure_check();
                if(azure_check_screen&&(azure_check.view().phase==LoginPhase::Ready||azure_check.view().phase==LoginPhase::AzureReading))
                    draw_azure_inventory(canvas,cloud_config,azure_subscription,azure_group,azure_check.azure_view(),azure_check.busy());
                else if(azure_check_screen)draw_azure_check(canvas,cloud_config,azure_check.view());
                else draw_cloud_connection(canvas,cloud_config,cloud_target,cloud_results,cloud_connection_notice);
                present();SDL_Delay(16);continue;
            }
            if(cloud_connection_screen){
                Lines lines;
                if(cloud_probe.active()){
                    if(buttons&HidNpadButton_B)cloud_probe.cancel(lines);
                    else cloud_probe.tick(lines);
                    cloud_results.set(cloud_target,cloud_probe.snapshot());
                }else if(buttons&HidNpadButton_B){
                    cloud_connection_screen=false;azure_check_screen=false;azure_check.clear();cloud_config={};cloud_probe.clear_result();cloud_results.clear();cloud_connection_notice.clear();
                }else if(buttons&HidNpadButton_Minus&&cloud_config.provider==CloudProvider::Azure){
                    azure_check.clear();azure_subscription.clear();azure_group.clear();azure_check_screen=true;
                }else if(buttons&(HidNpadButton_L|HidNpadButton_R)){
                    cloud_target=cloud_target==CloudEndpoint::Identity?CloudEndpoint::ControlPlane:CloudEndpoint::Identity;cloud_probe.clear_result();
                }else if(buttons&HidNpadButton_X){
                    if(cloud_config.profile.empty())cloud_connection_notice="Activate a matching cloud profile first.";
                    else{
                        std::string value;
                        if(keyboard(value,cloud_config.provider==CloudProvider::AWS?"IAM Identity Center region (no credentials)":"Entra tenant ID (GUID, no credentials)",64)){
                            bool valid=cloud_config.provider==CloudProvider::AWS?valid_cloud_region(value):valid_cloud_guid(value);
                            if(valid){if(cloud_config.provider==CloudProvider::AWS)cloud_config.region=value;else cloud_config.tenant=value;cloud_probe.clear_result();cloud_results.clear();cloud_connection_notice="Configuration edited / ZR saves.";}
                            else cloud_connection_notice="Invalid or unsupported configuration.";
                        }
                    }
                }else if(buttons&HidNpadButton_Y&&cloud_config.provider==CloudProvider::Azure){
                    std::string value;
                    if(!cloud_config.profile.empty()&&keyboard(value,"Approved application client ID (GUID, no credentials)",36)){
                        if(valid_cloud_guid(value)){cloud_config.client=value;cloud_probe.clear_result();cloud_results.clear();cloud_connection_notice="Client ID edited / ZR saves.";}
                        else cloud_connection_notice="Invalid client ID.";
                    }
                }else if(buttons&HidNpadButton_ZL){
                    cloud_config.region.clear();cloud_config.tenant.clear();cloud_config.client.clear();cloud_results.clear();cloud_probe.clear_result();
                    cloud_connection_notice="Configuration cleared / ZR saves.";
                }else if(buttons&HidNpadButton_ZR){
                    auto next=profiles;bool saved=false;cloud_connection_notice.clear();
                    for(size_t n=0;n<next.items().size();++n){
                        auto item=next.items()[n];
                        if(item.name!=cloud_config.profile||item.service!=cloud_provider_name(cloud_config.provider))continue;
                        item.cloud_region=cloud_config.region;item.cloud_tenant=cloud_config.tenant;item.cloud_client=cloud_config.client;
                        if(next.upsert(n,item,cloud_connection_notice)){saved=save_profiles(next);if(!saved)cloud_connection_notice=notice;}
                        break;
                    }
                    if(saved)cloud_connection_notice="Non-secret setup saved locally.";
                    else if(cloud_connection_notice.empty())cloud_connection_notice="Select a matching writable profile.";
                }else if(buttons&HidNpadButton_A){
                    if(curl_ok&&romfs)cloud_probe.start_cloud(cloud_config,cloud_target,"romfs:/ca-bundle.pem",lines);
                    else cloud_probe.unavailable("Socket, curl or ROMFS unavailable.");
                    cloud_results.set(cloud_target,cloud_probe.snapshot());cloud_connection_notice.clear();
                }
                if(azure_check_screen)draw_azure_check(canvas,cloud_config,azure_check.view());
                else if(cloud_connection_screen)draw_cloud_connection(canvas,cloud_config,cloud_target,cloud_results,cloud_connection_notice);
                else {const auto* profile=cloud_profile();draw_cloud(canvas,cloud,profile?profile->name:"",profile?profiles.environment_name(profile->environment):"",cloud_notice);}
                present();SDL_Delay(16);continue;
            }
            if(cloud.inspecting()){
                if(buttons&HidNpadButton_B)cloud.close_detail();
                else if(buttons&HidNpadButton_L)cloud.move_page(-1);
                else if(buttons&HidNpadButton_R)cloud.move_page(1);
                else if(buttons&HidNpadButton_Up)cloud.move(-1);
                else if(buttons&HidNpadButton_Down)cloud.move(1);
                const auto* profile=cloud_profile();
                draw_cloud(canvas,cloud,profile?profile->name:"",profile?profiles.environment_name(profile->environment):"",cloud_notice);
            }else if((buttons&HidNpadButton_B)&&!cloud.filtered()){
                cloud.replace({});cloud_notice.clear();cloud_screen=false;dashboard_screen=return_home;draw_base();
            }else{
                auto p=cloud.snapshot().provider;
                if(buttons&HidNpadButton_B){
                    cloud.reset_filters();cloud_notice.clear();
                }else if(buttons&HidNpadButton_Minus){
                    cloud_notice=cloud.inspect()?"":"No matching resource.";
                }else if(buttons&HidNpadButton_ZL){
                    std::string term;
                    if(keyboard(term,"Find by name or location (no secrets)",96)){
                        cloud_notice=cloud.search(term)?"":"Use letters, numbers, dots, underscores or hyphens.";
                    }
                }else if(buttons&HidNpadButton_ZR){
                    cloud.next_state();cloud_notice.clear();
                }else if(buttons&(HidNpadButton_Left|HidNpadButton_Right)){
                    cloud.replace(demo_cloud(p==CloudProvider::AWS?CloudProvider::Azure:CloudProvider::AWS));cloud_notice="Fictional demo / no network";
                }else if(buttons&HidNpadButton_Y){
                    cloud.replace(demo_cloud(p));cloud_notice="Fictional demo / no network";
                }else if(buttons&HidNpadButton_A){
                    const auto* profile=cloud_profile();
                    cloud_config={};cloud_config.provider=p;
                    if(profile&&profile->service==cloud_provider_name(p)){cloud_config.profile=profile->name;cloud_config.region=profile->cloud_region;cloud_config.tenant=profile->cloud_tenant;cloud_config.client=profile->cloud_client;}
                    cloud_target=CloudEndpoint::Identity;cloud_probe.clear_result();cloud_results.clear();cloud_connection_notice.clear();cloud_connection_screen=true;
                }else if(buttons&HidNpadButton_X){
                    const auto* profile=cloud_profile();
                    CloudSnapshot next;
                    if(!profile||profile->service!=cloud_provider_name(p))cloud_notice="Activate a matching AWS/Azure profile first.";
                    else if(load_cloud_inventory(p==CloudProvider::AWS?"sdmc:/switch/DevOpsNX2/aws.tsv":"sdmc:/switch/DevOpsNX2/azure.tsv",p,profile->name,next,cloud_notice))cloud.replace(std::move(next));
                }else if(buttons&HidNpadButton_L)cloud.move_kind(-1);
                else if(buttons&HidNpadButton_R)cloud.move_kind(1);
                else if(buttons&HidNpadButton_Up)cloud.move(-1);
                else if(buttons&HidNpadButton_Down)cloud.move(1);
                const auto* profile=cloud_profile();
                if(azure_check_screen)draw_azure_check(canvas,cloud_config,azure_check.view());
                else if(cloud_connection_screen)draw_cloud_connection(canvas,cloud_config,cloud_target,cloud_results,cloud_connection_notice);
                else draw_cloud(canvas,cloud,profile?profile->name:"",profile?profiles.environment_name(profile->environment):"",cloud_notice);
            }
            present();SDL_Delay(16);continue;
        }
        if(cluster_screen){
            if(review_screen){
                if(live_screen){
                    const char* ca=curl_ok&&romfs?"romfs:/ca-bundle.pem":nullptr;
                    if(detail_screen){
                        if(cluster_review.active()){
                            if(buttons&HidNpadButton_B)cluster_review.cancel();
                            else cluster_review.tick();
                        }else if(buttons&HidNpadButton_B){cluster_review.reset_detail();detail_screen=false;}
                        else if(buttons&HidNpadButton_A){
                            auto name=cluster_review.resource_detail().name;
                            cluster_review.start_detail(live_query,name,ca);detail_offset=0;
                        }else if(buttons&HidNpadButton_Up&&detail_offset) --detail_offset;
                        else if(buttons&HidNpadButton_Down&&detail_offset+5<cluster_review.resource_detail().fields.size())++detail_offset;
                        if(detail_screen)draw_cluster_detail(canvas,live_query,cluster_review.resource_detail(),detail_offset);
                        else draw_cluster_live(canvas,cluster_review.endpoint(),live_query,cluster_review.live(),live_selected,live_filter);
                        present();SDL_Delay(16);continue;
                    }
                    const auto visible=live_visible_names(cluster_review.live(),live_filter);
                    if(cluster_review.active()){
                        if(buttons&HidNpadButton_B)cluster_review.cancel();
                        else cluster_review.tick();
                    }else if(buttons&HidNpadButton_B){
                        cluster_review.reset_live();live_filter.clear();live_screen=false;
                    }else if(buttons&HidNpadButton_Left){
                        live_query.projects=!live_query.projects;cluster_review.reset_live();live_filter.clear();live_selected=0;
                    }else if(buttons&HidNpadButton_Right&&live_query.projects&&cluster_review.live().phase==LivePhase::Ready&&live_selected<visible.size()){
                        live_query.space=visible[live_selected];access_query.space=live_query.space;cluster_review.reset_result();
                        live_query.projects=false;cluster_review.reset_live();live_filter.clear();live_selected=0;
                    }else if(!live_query.projects&&buttons&HidNpadButton_Right&&cluster_review.live().phase==LivePhase::Ready&&live_selected<visible.size()){
                        auto name=visible[live_selected];
                        cluster_review.start_detail(live_query,name,ca);detail_screen=true;detail_offset=0;
                    }else if(buttons&HidNpadButton_ZL){
                        if(!live_filter.empty()){live_filter.clear();live_selected=0;}
                        else {std::string v;if(keyboard(v,"Filter current page by name (no credentials)",63)){live_filter=v;live_selected=0;}}
                    }else if(!live_query.projects&&buttons&HidNpadButton_ZR){
                        std::string name;
                        if(keyboard(name,"Authorized object name (no credentials)",253)&&!detail_path(live_query,name).empty()){
                            cluster_review.start_detail(live_query,name,ca);detail_screen=true;detail_offset=0;
                        }
                    }else if(buttons&HidNpadButton_X&&!live_query.projects){
                        std::string v;if(keyboard(v,"Authorized namespace / project",63)&&valid_access_namespace(v)){
                            live_query.space=v;access_query.space=v;cluster_review.reset_result();cluster_review.reset_live();live_filter.clear();live_selected=0;
                        }
                    }else if(buttons&HidNpadButton_A){
                        cluster_review.start_live(live_query,ca);live_selected=0;
                    }else if(buttons&HidNpadButton_Y){
                        if(cluster_review.live().phase==LivePhase::Ready&&!cluster_review.live().page.continuation.empty()){cluster_review.start_live(live_query,ca,true);live_selected=0;}
                    }else if(!live_query.projects&&(buttons&HidNpadButton_L||buttons&HidNpadButton_R)){
                        live_query.kind=static_cast<ResourceKind>((int(live_query.kind)+(buttons&HidNpadButton_R?1:6))%int(cluster_kind_count));
                        access_query.kind=live_query.kind;cluster_review.reset_result();cluster_review.reset_live();live_filter.clear();live_selected=0;
                    }else if(!visible.empty()){
                        if(buttons&HidNpadButton_Up&&live_selected) --live_selected;
                        else if(buttons&HidNpadButton_Down&&live_selected+1<visible.size())++live_selected;
                    }
                    if(detail_screen)draw_cluster_detail(canvas,live_query,cluster_review.resource_detail(),detail_offset);
                    else if(live_screen)draw_cluster_live(canvas,cluster_review.endpoint(),live_query,cluster_review.live(),live_selected,live_filter);
                    else draw_cluster_access(canvas,cluster_review.endpoint(),access_query,cluster_review.has_token(),cluster_review.state());
                    present();SDL_Delay(16);continue;
                }
                if(login_screen){
                    const char* ca=curl_ok&&romfs?"romfs:/ca-bundle.pem":nullptr;
                    if(cluster_login.busy()){
                        if(buttons&HidNpadButton_B)cluster_login.cancel();
                        else cluster_login.tick(cluster_review);
                    }else if(buttons&HidNpadButton_B){
                        cluster_login.cancel();login_screen=false;
                    }else if(cluster_login.view().phase==LoginPhase::DeviceWaiting){
                        if(buttons&HidNpadButton_A)cluster_login.device_poll(ca);
                        else cluster_login.tick(cluster_review);
                    }else if(buttons&HidNpadButton_X){
                        cluster_review.remove_token();cluster_login.select(cluster_login.view().method);
                    }else if(buttons&HidNpadButton_L||buttons&HidNpadButton_R){
                        int delta=buttons&HidNpadButton_R?1:2;
                        auto method=static_cast<LoginMethod>((int(cluster_login.view().method)+delta)%3);
                        cluster_review.remove_token();cluster_login.select(method);
                    }else if(buttons&HidNpadButton_ZL&&cluster_login.view().method==LoginMethod::Device&&!cluster_review.has_token()){
                        login_id_token=!login_id_token;
                    }else if(buttons&HidNpadButton_A&&!cluster_review.endpoint().empty()){
                        auto method=cluster_login.view().method;
                        if(cluster_login.view().phase==LoginPhase::Ready||cluster_review.has_token()){
                            login_screen=false;
                        }else if(method==LoginMethod::Token){
                            if(read_cluster_token(cluster_review))login_screen=false;
                        }else if(method==LoginMethod::Password){
                            if(cluster_login.view().phase==LoginPhase::PasswordRequired)read_cluster_password(cluster_login,ca);
                            else{
                                std::string origin,user;
                                if(keyboard(origin,"Trusted OpenShift OAuth origin (https://host)",253)&&keyboard(user,"OpenShift username",128))
                                    cluster_login.password_probe(origin,user,ca);
                            }
                        }else{
                            std::string auth,token_endpoint,client,scope;
                            if(keyboard(auth,"Approved device authorization HTTPS endpoint",512)&&
                               keyboard(token_endpoint,"Approved token HTTPS endpoint (same origin)",512)&&
                               keyboard(client,"Registered public OIDC client ID",128)&&
                               keyboard(scope,"Approved scope (e.g. openid)",256))
                                cluster_login.device_start(auth,token_endpoint,client,scope,login_id_token,ca);
                        }
                    }
                    if(login_screen)draw_cluster_login(canvas,cluster_review.endpoint(),cluster_login.view(),cluster_review.has_token(),login_id_token);
                    else draw_cluster_access(canvas,cluster_review.endpoint(),access_query,cluster_review.has_token(),cluster_review.state());
                    present();SDL_Delay(16);continue;
                }
                if(cluster_review.active()){
                    if(buttons&HidNpadButton_B)cluster_review.cancel();
                    else cluster_review.tick();
                }else if(buttons&HidNpadButton_B){
                    cluster_review.clear();cluster_login.clear();login_screen=false;live_screen=false;detail_screen=false;review_screen=false;
                }else if(buttons&HidNpadButton_X){
                    std::string v;
                    if(keyboard(v,"Authorized namespace / project",63)&&valid_access_namespace(v)){
                        access_query.space=v;cluster_review.reset_result();
                    }
                }else if(buttons&HidNpadButton_Right&&cluster_review.has_token()){
                    live_query={access_query.space,access_query.kind,access_query.space.empty(),false};
                    for(const auto& p:profiles.items())if(p.name==active)live_query.openshift=p.service=="OpenShift";
                    cluster_review.reset_live();live_filter.clear();live_selected=0;live_screen=true;detail_screen=false;
                }else if(buttons&HidNpadButton_Y){
                    login_screen=true;
                }else if(buttons&HidNpadButton_A){
                    cluster_review.start(access_query,curl_ok&&romfs?"romfs:/ca-bundle.pem":nullptr);
                }else{
                    int kd=(buttons&HidNpadButton_R?1:0)-(buttons&HidNpadButton_L?1:0);
                    int vd=(buttons&HidNpadButton_ZR?1:0)-(buttons&HidNpadButton_ZL?1:0);
                    if(kd||vd){
                        access_query.kind=static_cast<ResourceKind>((int(access_query.kind)+kd+int(cluster_kind_count))%int(cluster_kind_count));
                        access_query.verb=static_cast<AccessVerb>((int(access_query.verb)+vd+5)%5);
                        cluster_review.reset_result();
                    }
                }
                if(review_screen)draw_cluster_access(canvas,cluster_review.endpoint(),access_query,cluster_review.has_token(),cluster_review.state());
                else draw_cluster(canvas,cluster,cluster_notice);
                present();SDL_Delay(16);continue;
            }
            if(buttons&HidNpadButton_A){
                cluster_review.clear();cluster_login.clear();login_screen=false;live_screen=false;detail_screen=false;access_query={};access_query.kind=cluster.kind();
                for(const auto& p:profiles.items())if(p.name==active&&(p.service=="OpenShift"||p.service=="Kubernetes"))cluster_review.configure(p.host,p.port?p.port:default_port(p.service));
                review_screen=true;
            }else if(buttons&HidNpadButton_B){cluster_screen=false;dashboard_screen=return_home;cluster.replace({});cluster_notice.clear();}
            else if(buttons&HidNpadButton_X){
                ClusterSnapshot next;
                if(load_cluster_snapshot("sdmc:/switch/DevOpsNX2/cluster.tsv",next,cluster_notice))cluster.replace(std::move(next));
            }else if(buttons&HidNpadButton_Y){cluster.replace(demo_cluster());cluster_notice="Fictional data / no network";}
            else{
                if(buttons&HidNpadButton_ZL)cluster.move_namespace(-1);
                else if(buttons&HidNpadButton_ZR)cluster.move_namespace(1);
                if(buttons&HidNpadButton_L)cluster.move_kind(-1);
                else if(buttons&HidNpadButton_R)cluster.move_kind(1);
                if(buttons&HidNpadButton_Up)cluster.move(-1);
                else if(buttons&HidNpadButton_Down)cluster.move(1);
            }
            if(cluster_screen&&review_screen)draw_cluster_access(canvas,cluster_review.endpoint(),access_query,cluster_review.has_token(),cluster_review.state());
            else if(cluster_screen)draw_cluster(canvas,cluster,cluster_notice);
            else draw_base();
            present();SDL_Delay(16);continue;
        }
        if(github_screen) {
            if(jobs_screen){
                const auto& runs=github.state().workflows.items;
                const auto visible=visible_run_indices(github.state(),workflow_filter);
                if(workflow_selected>=visible.size()){jobs_screen=false;job_lookup.cancel();job_lookup.clear();}
                else if(buttons&HidNpadButton_B){
                    if(job_lookup.active())job_lookup.cancel();
                    else{jobs_screen=false;job_lookup.clear();}
                }else if(!job_lookup.active()){
                    const auto& jobs=job_lookup.state().jobs.items;
                    if(buttons&HidNpadButton_A){
                        job_selected=step_selected=0;
                        job_lookup.start(repo_target,curl_ok&&romfs?"romfs:/ca-bundle.pem":nullptr,GitHubView::Jobs,runs[visible[workflow_selected]].id,&github_session);
                    }else if(!jobs.empty()){
                        if((buttons&HidNpadButton_L)&&job_selected>0){--job_selected;step_selected=0;}
                        if((buttons&HidNpadButton_R)&&job_selected+1<jobs.size()){++job_selected;step_selected=0;}
                        if(job_selected<jobs.size()){
                            if((buttons&HidNpadButton_Up)&&step_selected>0)--step_selected;
                            if((buttons&HidNpadButton_Down)&&step_selected+1<jobs[job_selected].steps.size())++step_selected;
                        }
                    }
                }
                job_lookup.tick();draw_git();present();SDL_Delay(16);continue;
            }
            if(buttons&HidNpadButton_B){
                if(github.active())github.cancel();
                else {github_screen=false;dashboard_screen=return_home;github.clear();repo_target.clear();github_session.clear();auth_notice.clear();job_lookup.clear();}
            }else if(!github.active()){
                if(buttons&HidNpadButton_X){std::string value;if(keyboard(value,"GitHub owner/repository (no secrets)",140)){
                    github.clear();job_lookup.clear();github_session.clear();auth_notice.clear();
                    repo_target=valid_repo_target(value)?value:std::string{};workflow_selected=0;workflow_filter=RunFilter::All;
                }}
                else if(buttons&HidNpadButton_ZL){
                    github.clear();job_lookup.clear();workflow_selected=0;workflow_filter=RunFilter::All;
                    if(github_session.active()){github_session.clear();auth_notice="Token removed / public mode";}
                    else if(!valid_repo_target(repo_target))auth_notice="Set repository with X first";
                    else if(read_github_token(github_session,repo_target))auth_notice="Token loaded / not verified";
                    else auth_notice="Token rejected or entry cancelled";
                }
                else if(buttons&HidNpadButton_Y){
                    github_view=github_view==GitHubView::Actions?GitHubView::Repository:GitHubView::Actions;
                    github.clear();workflow_selected=0;workflow_filter=RunFilter::All;
                }else if(buttons&HidNpadButton_A){workflow_selected=0;auth_notice.clear();github.start(repo_target,curl_ok&&romfs?"romfs:/ca-bundle.pem":nullptr,github_view,{},&github_session);}
                else if(github_view==GitHubView::Actions){
                    const auto& runs=github.state().workflows.items;
                    if(buttons&(HidNpadButton_L|HidNpadButton_R)){
                        workflow_filter=static_cast<RunFilter>((size_t(workflow_filter)+(buttons&HidNpadButton_R?1:run_filter_count-1))%run_filter_count);workflow_selected=0;
                    }
                    const auto visible=visible_run_indices(github.state(),workflow_filter);
                    if((buttons&HidNpadButton_ZR)&&workflow_selected<visible.size()){
                        jobs_screen=true;job_selected=step_selected=0;
                        job_lookup.start(repo_target,curl_ok&&romfs?"romfs:/ca-bundle.pem":nullptr,GitHubView::Jobs,runs[visible[workflow_selected]].id,&github_session);
                    }
                    const size_t count=visible.size();
                    if(!jobs_screen&&(buttons&HidNpadButton_Up)&&workflow_selected>0)--workflow_selected;
                    if(!jobs_screen&&(buttons&HidNpadButton_Down)&&workflow_selected+1<count)++workflow_selected;
                }
            }
            if(github_screen){github.tick();draw_git();}
            else draw_base();
            present();SDL_Delay(16);continue;
        }
        if(diagnostics_screen) {
            Lines lines;
            if(buttons&HidNpadButton_B) {
                if(!probe.cancel(lines)) { diagnostics_screen=false; dashboard_screen=return_home; }
            } else if(!probe.active()) {
                if(buttons&HidNpadButton_Y) {
                    const auto network_lines=network?network_status():Lines{"Socket service unavailable."};
                    local_ip=network_lines.empty()?"Local IPv4 unavailable":network_lines.front();
                    for(const auto& line:network_lines) add(line);
                } else if(buttons&HidNpadButton_A) start_tls(lines,false);
            }
            for(const auto& line:lines) add(line);
            Lines result;
            if(probe.tick(result)) for(const auto& line:result) add(line);
            if(diagnostics_screen) draw_diagnostics(canvas,network,curl_ok&&romfs,local_ip,probe.snapshot());
            else draw_base();
            present(); SDL_Delay(16); continue;
        }
        if(catalog_screen) {
            const auto& groups=command_catalog();
            if(buttons&HidNpadButton_B) { catalog_screen=false; dashboard_screen=return_home; }
            else {
                if(buttons&HidNpadButton_L) { catalog_group=(catalog_group+groups.size()-1)%groups.size(); catalog_selected=0; }
                if(buttons&HidNpadButton_R) { catalog_group=(catalog_group+1)%groups.size(); catalog_selected=0; }
                const auto& refs=groups[catalog_group].commands;
                if(buttons&HidNpadButton_Up) catalog_selected=(catalog_selected+refs.size()-1)%refs.size();
                if(buttons&HidNpadButton_Down) catalog_selected=(catalog_selected+1)%refs.size();
                if(buttons&HidNpadButton_A) {
                    palette.remember(refs[catalog_selected].command);
                    for(const auto& line:reference_lines(refs[catalog_selected])) add(line);
                    catalog_screen=false; dashboard_screen=false; // Reference output belongs in the terminal.
                }
            }
            if(catalog_screen) draw_catalog(canvas,catalog_group,catalog_selected);
            else draw_base();
            present(); SDL_Delay(16); continue;
        }
        if(ssh_screen) {
            if(buttons&HidNpadButton_B) {
                if(!ssh.cancel(ssh_result)) { ssh_screen=false; dashboard_screen=return_home; ssh_ip.clear(); ssh_pin.clear(); ssh_result.clear(); ssh.clear_result(); }
            } else if(!ssh.active()) {
                if(buttons&HidNpadButton_Up) ssh_field=(ssh_field+2)%3;
                if(buttons&HidNpadButton_Down) ssh_field=(ssh_field+1)%3;
                if(buttons&HidNpadButton_A) {
                    if(ssh_field==0) { std::string v; if(keyboard(v,"Authorized lab IPv4",15)) { ssh_ip=v; ssh.clear_result(); ssh_result={"Address edited. Verify identity again."}; } }
                    else if(ssh_field==1) { std::string v; if(keyboard(v,"Trusted SHA256 fingerprint",50)) { ssh_pin=v; ssh.clear_result(); ssh_result={"Fingerprint edited. Verify identity again."}; } }
                    else if(ssh_available) ssh.start(ssh_ip,ssh_pin,ssh_result);
                    else ssh_result={"SSH backend or socket service unavailable."};
                }
            }
            if(ssh_screen) { ssh.tick(ssh_result); draw_ssh(canvas,ssh_ip,ssh_pin,ssh_field,ssh.active()?ssh.phase():ssh.outcome(),ssh_result,ssh_available,ssh.elapsed_ms()); }
            else draw_base();
            present(); SDL_Delay(16); continue;
        }
        if(profile_screen) {
            if(environment_screen){
                const auto count=profiles.environments().size();
                if(environment_delete){
                    if(buttons&HidNpadButton_B)environment_delete=false;
                    else if(buttons&HidNpadButton_A){
                        auto next=profiles;
                        if(next.erase_environment(environment_selected,notice)&&save_profiles(next)){
                            environment_selected=std::min(environment_selected,profiles.environments().size()-1);
                            profile_browser.clamp(profiles);
                        }
                        environment_delete=false;
                    }
                }else if(buttons&HidNpadButton_B){environment_screen=false;notice.clear();}
                else{
                    if(buttons&HidNpadButton_Up)environment_selected=(environment_selected+count-1)%count;
                    if(buttons&HidNpadButton_Down)environment_selected=(environment_selected+1)%count;
                    const auto e=profiles.environments()[environment_selected];auto next=profiles;
                    if(buttons&HidNpadButton_X){
                        std::string name;
                        if(profiles.writable()&&keyboard(name,"New environment name (no secrets)",48)&&next.add_environment(name,notice)&&save_profiles(next))environment_selected=profiles.environments().size()-1;
                    }else if(buttons&HidNpadButton_Y){
                        std::string name;
                        if(profiles.writable()&&keyboard(name,"Rename category (no secrets)",48)&&next.update_environment(environment_selected,name,e.color,e.critical,notice))save_profiles(next);
                    }else if(buttons&HidNpadButton_ZR){
                        if(!profiles.writable()||environment_selected<3)notice="Built-in or read-only category.";
                        else if(profiles.count_environment(e.id))notice="Move assigned profiles first.";
                        else environment_delete=true;
                    }else if(buttons&HidNpadButton_A){
                        if(next.update_environment(environment_selected,e.name,e.color,!e.critical,notice))save_profiles(next);
                    }else if(buttons&(HidNpadButton_L|HidNpadButton_R)){
                        const auto& colors=environment_colors();auto it=std::find(colors.begin(),colors.end(),e.color);
                        size_t n=it==colors.end()?0:size_t(it-colors.begin());
                        n=(n+colors.size()+(buttons&HidNpadButton_R?1:colors.size()-1))%colors.size();
                        if(next.update_environment(environment_selected,e.name,colors[n],e.critical,notice))save_profiles(next);
                    }
                }
                if(environment_screen)draw_environments(canvas,profiles,environment_selected,environment_delete,notice);
                else draw_profiles(canvas,profiles,profile_browser,active,notice,false,{},0,false);
                present();SDL_Delay(16);continue;
            }
            if(editing) {
                if(buttons&HidNpadButton_B) { editing=false; notice="Edit cancelled."; }
                else if(buttons&HidNpadButton_Y) {
                    auto next=profiles;
                    if(next.upsert(edit_index,draft,notice)) {
                        const auto old=edit_index<profiles.items().size()?profiles.items()[edit_index].name:std::string{};
                        if(save_profiles(next)) { if(!old.empty()&&active==old) active=draft.name; profile_browser.select_index(profiles,edit_index); editing=false; }
                    }
                } else {
                    if(buttons&HidNpadButton_Up) field=(field+4)%5;
                    if(buttons&HidNpadButton_Down) field=(field+1)%5;
                    if(buttons&HidNpadButton_L) cycle(-1);
                    if(buttons&HidNpadButton_R) cycle(1);
                    if(buttons&HidNpadButton_A) {
                        if(field==0) { std::string name; if(keyboard(name,"Profile label (no secrets)",32)) draft.name=name; }
                        else if(field==3){std::string value;if(keyboard(value,"Hostname only, no credentials",253))draft.host=value;}
                        else if(field==4){
                            std::string value;if(keyboard(value,"Port (0 = default)",5)){
                                unsigned port=0;bool valid=!value.empty()&&value.size()<=5;
                                for(char ch:value){if(ch<'0'||ch>'9'){valid=false;break;}port=port*10+unsigned(ch-'0');}
                                if(valid&&port<=65535)draft.port=port;else notice="Invalid port.";
                            }
                        }else cycle(1);
                    }
                }
            } else if(deleting) {
                if(buttons&HidNpadButton_B) { deleting=false; notice="Delete cancelled."; }
                else if(buttons&HidNpadButton_A) {
                    auto next=profiles;
                    if(delete_index<profiles.items().size()) {
                        const auto old=profiles.items()[delete_index].name;
                        if(next.erase(delete_index)&&save_profiles(next)) {
                            if(active==old) active.clear();
                            profile_browser.clamp(profiles);
                        }
                    }
                    deleting=false;
                }
            } else if(buttons&HidNpadButton_B || buttons&HidNpadButton_Minus) { profile_screen=false; dashboard_screen=return_home; }
            else {
                const auto count=profiles.items().size();
                if(touch_filter>=0) { if(touch_filter==0)profile_browser.cycle_filter(1);else profile_browser.cycle_environment(profiles,1);buttons=0; }
                else if(touch_row>=0) { profile_browser.select_row(profiles,profile_browser.page_start()+size_t(touch_row)); buttons=0; }
                if(buttons&HidNpadButton_L) profile_browser.cycle_filter(-1);
                if(buttons&HidNpadButton_R) profile_browser.cycle_filter(1);
                if(buttons&HidNpadButton_Left)profile_browser.cycle_environment(profiles,-1);
                if(buttons&HidNpadButton_Right)profile_browser.cycle_environment(profiles,1);
                if(buttons&HidNpadButton_Up) profile_browser.move(profiles,-1);
                if(buttons&HidNpadButton_Down) profile_browser.move(profiles,1);
                const auto profile_selected=profile_browser.selected(profiles);
                if(buttons&HidNpadButton_ZL){environment_screen=true;environment_delete=false;environment_selected=0;notice.clear();}
                else if(buttons&HidNpadButton_X) {
                    if(!profiles.writable()) notice="Profile file is read-only.";
                    else if(count>=ProfileStore::limit) notice="Profile limit reached.";
                    else { edit_index=count; draft={"",services[profile_browser.filter()?profile_browser.filter()-1:0],profile_browser.environment_filter().empty()?"dev":profile_browser.environment_filter()}; field=0; editing=true; notice.clear(); }
                } else if(profile_selected && (buttons&HidNpadButton_Y)) {
                    if(profiles.writable()) { edit_index=*profile_selected; draft=profiles.items()[*profile_selected]; field=0; editing=true; notice.clear(); }
                    else notice="Profile file is read-only.";
                } else if(profile_selected && (buttons&HidNpadButton_ZR)) {
                    if(profiles.writable()) {delete_index=*profile_selected; deleting=true; notice.clear();} else notice="Profile file is read-only.";
                } else if(profile_selected && (buttons&HidNpadButton_A)) {
                    active=profiles.items()[*profile_selected].name; notice="Selected locally. No connection established.";
                    add("Profile context selected (local only).",green); profile_screen=false; dashboard_screen=return_home;
                }
            }
            if(environment_screen)draw_environments(canvas,profiles,environment_selected,environment_delete,notice);
            else if(profile_screen) draw_profiles(canvas,profiles,profile_browser,active,notice,editing,draft,field,deleting);
            else draw_base();
            present(); SDL_Delay(16); continue;
        }
        if(palette_screen) {
            if(buttons&HidNpadButton_B) { palette_screen=false; }
            else if(buttons&HidNpadButton_X) {
                std::string query;
                if(keyboard(query,"Search public commands (no secrets)",200)) palette.search(query);
            } else if((buttons&HidNpadButton_Y)&&palette.group()==7&&!palette.searching()) {
                palette.clear_history();
            } else {
                if(buttons&HidNpadButton_L) palette.cycle(-1);
                if(buttons&HidNpadButton_R) palette.cycle(1);
                if(buttons&HidNpadButton_Up) palette.move(-1);
                if(buttons&HidNpadButton_Down) palette.move(1);
                if(buttons&HidNpadButton_A) {
                    const auto cmd=palette.selected();
                    if(!cmd.empty()) { palette_screen=false; run(cmd); }
                }
            }
            if(palette_screen) {draw_command_palette(canvas,palette);present();}
            SDL_Delay(16); continue;
        }
        if(!probe.active()&&(buttons&(HidNpadButton_Left|HidNpadButton_Right))) {
            palette.open((buttons&HidNpadButton_Left)?7:0);palette_screen=true;
            draw_command_palette(canvas,palette);present();SDL_Delay(16);continue;
        }
        if(buttons&HidNpadButton_ZR) { open_ssh(); if(ssh_screen) { draw_ssh(canvas,ssh_ip,ssh_pin,ssh_field,ssh.active()?ssh.phase():ssh.outcome(),ssh_result,ssh_available,ssh.elapsed_ms()); present(); SDL_Delay(16); continue; } }
        if(buttons&HidNpadButton_ZL) { open_catalog(); if(catalog_screen) { draw_catalog(canvas,catalog_group,catalog_selected); present(); SDL_Delay(16); continue; } }
        if(buttons&HidNpadButton_Minus) { open_profiles(); if(profile_screen) { draw_profiles(canvas,profiles,profile_browser,active,notice,editing,draft,field,deleting); present(); SDL_Delay(16); continue; } }
        if(buttons&HidNpadButton_L) selected=(selected+devops::shortcuts.size()-1)%devops::shortcuts.size();
        if(buttons&HidNpadButton_R) selected=(selected+1)%devops::shortcuts.size();
        if(buttons&HidNpadButton_Up) scroll=std::min(scroll+3,std::max(0,int(loglines.size())-terminal_visible));
        if(buttons&HidNpadButton_Down) scroll=std::max(0,scroll-3);
        if(buttons&HidNpadButton_B) {
            devops::Lines lines;
            if(probe.cancel(lines)) for(const auto& line:lines) add(line,muted);
            else { dashboard_screen=true; draw_base(); present(); SDL_Delay(16); continue; }
        }
        if(buttons&HidNpadButton_Y) run("clear");
        if(buttons&HidNpadButton_A) run(devops::shortcuts[selected]);
        if(running && !ssh_screen && !profile_screen && !catalog_screen && !diagnostics_screen && !github_screen && !cluster_screen && (buttons&HidNpadButton_X)) {
            if(probe.active()) add("Cancel or finish HTTPS before opening the keyboard.",muted);
            else {
                std::string command;
                if(keyboard(command)) {
                    const auto canonical=canonical_command(command);
                    if(!canonical.empty()) run(canonical);
                    else {
                        palette.search(command);
                        if(!palette.entries().empty()) palette_screen=true;
                        else run(command);
                    }
                }
            }
        }
        devops::Lines result;
        if(running && probe.tick(result)) for(const auto& line:result) add(line);
        if(running) {
            if(cluster_screen) draw_cluster(canvas,cluster,cluster_notice);
            else if(github_screen) draw_git();
            else if(diagnostics_screen) draw_diagnostics(canvas,network,curl_ok&&romfs,local_ip,probe.snapshot());
            else if(catalog_screen) draw_catalog(canvas,catalog_group,catalog_selected);
            else if(ssh_screen) draw_ssh(canvas,ssh_ip,ssh_pin,ssh_field,ssh.active()?ssh.phase():ssh.outcome(),ssh_result,ssh_available,ssh.elapsed_ms());
            else if(profile_screen) draw_profiles(canvas,profiles,profile_browser,active,notice,editing,draft,field,deleting);
            else if(palette_screen) draw_command_palette(canvas,palette);
            else draw_base();
            present();
        }
        SDL_Delay(16);
    }
    devops::Lines discarded; probe.cancel(discarded); cloud_probe.cancel(discarded); ssh.cancel(discarded); github.cancel(); job_lookup.cancel(); github_session.clear(); cluster_review.clear(); cluster_login.clear(); azure_check.clear();
    SDL_DestroyTexture(texture); SDL_DestroyRenderer(renderer); SDL_DestroyWindow(window); SDL_Quit();
    if(curl_ok) curl_global_cleanup();
    if(romfs) romfsExit();
    if(network) socketExit();
    return 0;
}
