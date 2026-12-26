#pragma once
#include "profiles.hpp"
#include "cloud_inventory.hpp"
#include "cloud_connection.hpp"
#include "cluster_snapshot.hpp"
#include "cluster_access.hpp"
#include "cluster_live.hpp"
#include "cluster_detail.hpp"
#include "cluster_login_view.hpp"
#include "github_state.hpp"
#include "diagnostic_state.hpp"
#include "command_palette.hpp"
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
namespace devops {
constexpr int W=1280,H=720;
constexpr int terminal_visible=15, terminal_columns=80;
constexpr unsigned bg=0x0b111c, panel=0x141f30, ink=0xe7edf5, muted=0x93a4b9, green=0x58e6b0;
enum class Font { Small, Body, Strong, Heading, Mono };
int nav_at(int x,int y); // Sidebar hit test; -1 outside a section.
int dashboard_at(int x,int y); // Tool card hit test.
int dashboard_move(int current,int dx,int dy);
struct DashboardState {
    bool socket_ready=false, https_ready=false, ssh_ready=false;
    size_t profiles=0;
    bool profile_writable=true;
    std::string active_profile, service, environment;
    bool critical=false;
};
struct Entry { std::string text; unsigned color; };
class Canvas {
public:
    std::vector<uint32_t> pixels=std::vector<uint32_t>(W*H);
    void rect(int x,int y,int w,int h,unsigned c);
    void round_rect(int x,int y,int w,int h,int radius,unsigned c);
    void blend(int x,int y,unsigned c,unsigned alpha);
    void text(int x,int y,const std::string& str,unsigned color,Font face=Font::Body,int width=W);
    int measure(const std::string& str,Font face=Font::Body) const;
};
void draw_cluster_login(Canvas&,const std::string& endpoint,const LoginView&,bool token,bool id_token);
void draw_cluster_detail(Canvas&,const LiveQuery&,const DetailState&,size_t offset);
void draw_cluster_live(Canvas&,const std::string&,const LiveQuery&,const LiveState&,size_t selected,const std::string& filter={});
void draw_cluster_access(Canvas&,const std::string& endpoint,const AccessQuery&,bool token,const ClusterAccessState&);
void draw_cluster(Canvas&,const ClusterBrowser&,const std::string& notice);
void draw_github(Canvas&,const std::string&,const GitHubState&,const std::string& access="Public / no token");
void draw_actions(Canvas&,const std::string&,const GitHubState&,size_t selected,const std::string& access="Public / no token",RunFilter filter=RunFilter::All);
void draw_jobs(Canvas&,const std::string& target,const WorkflowRun&,const GitHubState&,size_t job,size_t step,const std::string& access="Public / no token");
void draw_diagnostics(Canvas&,bool socket_ready,bool https_ready,const std::string& local,const DiagnosticSnapshot&);
void draw_azure_inventory(Canvas&,const CloudConnection&,const std::string& subscription,const std::string& group,const AzureReadView&,bool busy);
void draw_azure_check(Canvas&,const CloudConnection&,const LoginView&);
void draw_cloud_connection(Canvas&,const CloudConnection&,CloudEndpoint,const CloudPreflightResults&,const std::string& notice);
void draw_cloud(Canvas&,const CloudBrowser&,const std::string& active,const std::string& environment,const std::string& notice);
void draw_dashboard(Canvas&,int selected,const DashboardState& state);
void draw_command_palette(Canvas&,const CommandPalette&);
void draw_terminal(Canvas&,size_t selected,const std::string& status,const std::deque<Entry>& log,int scroll,const std::string& context);
void draw_catalog(Canvas&,size_t group,size_t selected);
void draw_ssh(Canvas&,const std::string& ip,const std::string& pin,int field,const std::string& phase,const std::vector<std::string>& result,bool available,long elapsed_ms=0);
int profile_filter_at(int x,int y);
int profile_row_at(int x,int y);
void draw_environments(Canvas&,const ProfileStore&,size_t selected,bool confirming,const std::string& notice);
void draw_profiles(Canvas&,const ProfileStore&,const ProfileBrowser&,const std::string& active,const std::string& notice,bool editing,const Profile& draft,int field,bool deleting);
}
