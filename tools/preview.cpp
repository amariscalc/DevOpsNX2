#include "ui.hpp"
#include "core.hpp"
#include <fstream>
#include <iostream>
using namespace devops;
bool save(const Canvas& canvas,const std::string& path) {
    std::ofstream f(path,std::ios::binary);
    f<<"P6\n"<<W<<" "<<H<<"\n255\n";
    for(auto p:canvas.pixels) { char rgb[3]={char(p>>16),char(p>>8),char(p)}; f.write(rgb,3); }
    return bool(f);
}
int main(int argc,char** argv) {
    if(argc!=2) return 1;
    std::string base=argv[1],error; Canvas c; ProfileStore profiles;
    profiles.upsert(0,{"Demo cloud","AWS","dev","aws.example.invalid",443},error);
    profiles.upsert(1,{"Demo cluster","OpenShift","prod","cluster.example.invalid",6443},error);
    profiles.upsert(2,{"Demo terminal","SSH","dev"},error);
    profiles.upsert(3,{"Demo app","Azure","pre"},error);
    profiles.upsert(4,{"Demo AWS test","AWS","dev"},error);
    profiles.upsert(5,{"Demo Kubernetes","Kubernetes","dev"},error);
    profiles.add_environment("Integración QA",error);
    profiles.upsert(6,{"Demo source","GitHub Actions",profiles.environments().back().id,"github.example.invalid",443},error);
    DashboardState state{true,true,true,7,true,"Demo cloud","AWS","Certification/Development"};
    draw_dashboard(c,0,state);
    if(!save(c,base+"/dashboard.ppm")) return 1;
    DashboardState first_run{};
    draw_dashboard(c,1,first_run);
    if(!save(c,base+"/dashboard-first-run.ppm")) return 1;
    CloudBrowser cloud;cloud.replace(demo_cloud(CloudProvider::AWS));
    draw_cloud(c,cloud,"Demo cloud","Certification/Development","Fictional demo / no network");
    if(!save(c,base+"/cloud-aws.ppm"))return 1;
    cloud.replace(demo_cloud(CloudProvider::Azure));cloud.move_kind(2);
    draw_cloud(c,cloud,"","","Fictional demo / no network");
    if(!save(c,base+"/cloud-azure.ppm"))return 1;
    cloud.reset_filters();cloud.search("west");cloud.next_state();
    draw_cloud(c,cloud,"","","");
    if(!save(c,base+"/cloud-filtered.ppm"))return 1;
    CloudSnapshot approved;std::string status;
    parse_cloud_inventory("DEVOPSNX2_CLOUD_V1\tAWS\tDemo cloud\nEC2\tdemo-app\teu-west-1\tRunning\nRDS\tdemo-db\teu-west-1\tAvailable\n",CloudProvider::AWS,"Demo cloud",approved,status);
    cloud.replace(approved);draw_cloud(c,cloud,"Demo cloud","Certification/Development",status);
    if(!save(c,base+"/cloud-local.ppm"))return 1;
    approved.items.push_back({"EKS","analytics-development-platform-eu-west-1-blue-cluster-background-processing-workers","eu-west-1","Available"});
    cloud.replace(approved);cloud.move(-1);cloud.inspect();
    draw_cloud(c,cloud,"Demo cloud","Certification/Development","");
    if(!save(c,base+"/cloud-detail.ppm"))return 1;
    CloudConnection cfg;cfg.profile="Demo cloud";cfg.region="eu-west-1";
    DiagnosticSnapshot preflight;CloudPreflightResults checks;draw_cloud_connection(c,cfg,CloudEndpoint::Identity,checks,{});
    if(!save(c,base+"/cloud-aws-connection.ppm"))return 1;
    cfg.provider=CloudProvider::Azure;cfg.profile="Demo Azure";cfg.tenant="00000000-0000-0000-0000-000000000001";cfg.client="00000000-0000-0000-0000-000000000002";
    draw_cloud_connection(c,cfg,CloudEndpoint::Identity,checks,"Illustrative IDs only.");
    if(!save(c,base+"/cloud-azure-connection.ppm"))return 1;
    preflight.state=CheckState::Complete;preflight.phase="Complete";preflight.http_status=401;preflight.dns_ms=24;preflight.tcp_ms=51;preflight.tls_ms=132;preflight.total_ms=183;preflight.message="Illustrative transport result / not signed in.";
    checks.set(CloudEndpoint::ControlPlane,preflight);
    DiagnosticSnapshot failed;failed.state=CheckState::Failed;failed.phase="Failed";failed.message="Illustrative TLS failure / no credentials.";checks.set(CloudEndpoint::Identity,failed);
    draw_cloud_connection(c,cfg,CloudEndpoint::ControlPlane,checks,"Illustrative transport results only.");
    if(!save(c,base+"/cloud-preflight-result.ppm"))return 1;
    LoginView azure_view;azure_view.method=LoginMethod::Device;
    draw_azure_check(c,cfg,azure_view);
    if(!save(c,base+"/cloud-azure-signin.ppm"))return 1;
    azure_view.phase=LoginPhase::DeviceWaiting;azure_view.user_code="DEMO-CODE";
    azure_view.verification_uri="https://microsoft.com/devicelogin";
    azure_view.message="Fictional code / no live identity request.";
    draw_azure_check(c,cfg,azure_view);
    if(!save(c,base+"/cloud-azure-device.ppm"))return 1;
    azure_view.phase=LoginPhase::Ready;azure_view.user_code.clear();azure_view.verification_uri.clear();
    AzureReadView azure_rows;azure_rows.rows={{"demo-vm","Microsoft.Compute/virtualMachines","westeurope"},{"demo-aks","Microsoft.ContainerService/managedClusters","westeurope"},{"demo-storage","Microsoft.Storage/storageAccounts","westeurope"},{"demo-web","Microsoft.Web/sites","westeurope"}};
    azure_rows.notice="Fictional resource metadata / no live request.";
    draw_azure_inventory(c,cfg,"00000000-0000-0000-0000-000000000001","demo-resources",azure_rows,false);
    if(!save(c,base+"/cloud-azure-verified.ppm"))return 1;
    ClusterBrowser cluster;
    cluster.replace(demo_cluster());
    draw_cluster(c,cluster,"Fictional data / no network");
    if(!save(c,base+"/cluster-pods.ppm"))return 1;
    cluster.move_kind(1);cluster.move(-1);
    draw_cluster(c,cluster,"Fictional data / no network");
    if(!save(c,base+"/cluster-deployments.ppm"))return 1;
    cluster.move_kind(1);
    draw_cluster(c,cluster,"Fictional data / no network");
    if(!save(c,base+"/cluster-services.ppm"))return 1;
    cluster.move_kind(1);
    draw_cluster(c,cluster,"Fictional data / no network");
    if(!save(c,base+"/cluster-routes.ppm"))return 1;
    cluster.move_kind(1);
    draw_cluster(c,cluster,"Fictional data / no network");
    if(!save(c,base+"/cluster-pvcs.ppm"))return 1;
    cluster.move_kind(1);
    draw_cluster(c,cluster,"Fictional data / no network");
    if(!save(c,base+"/cluster-configmaps.ppm"))return 1;
    cluster.move_kind(1);
    draw_cluster(c,cluster,"Fictional data / no network");
    if(!save(c,base+"/cluster-secrets.ppm"))return 1;
    cluster.move_namespace(1);
    draw_cluster(c,cluster,"Fictional data / no network");
    if(!save(c,base+"/cluster-access-denied.ppm"))return 1;
    AccessQuery review{"demo-dev",ResourceKind::Pods,AccessVerb::List};
    draw_cluster_access(c,"https://cluster.example.invalid:6443",review,false,{});
    if(!save(c,base+"/cluster-review.ppm"))return 1;
    draw_cluster_access(c,"https://cluster.example.invalid:6443",review,true,{AccessDecision::Allowed,201});
    if(!save(c,base+"/cluster-review-allowed.ppm"))return 1;
    review.verb=AccessVerb::Delete;
    draw_cluster_access(c,"https://cluster.example.invalid:6443",review,true,{AccessDecision::NotAllowed,201});
    if(!save(c,base+"/cluster-review-denied.ppm"))return 1;
    LoginView login;
    draw_cluster_login(c,"https://cluster.example.invalid:6443",login,false,true);
    if(!save(c,base+"/cluster-login-token.ppm"))return 1;
    login.method=LoginMethod::Password;login.phase=LoginPhase::PasswordRequired;login.authority="https://oauth.example.invalid";
    login.message="Illustrative Basic challenge. Press A to enter password.";
    draw_cluster_login(c,"https://cluster.example.invalid:6443",login,false,true);
    if(!save(c,base+"/cluster-login-password.ppm"))return 1;
    login.method=LoginMethod::Device;login.phase=LoginPhase::DeviceWaiting;login.authority="https://identity.example.invalid";
    login.verification_uri="https://identity.example.invalid/device";login.user_code="DEMO-CODE";login.message="Illustrative device code. Complete sign-in on your phone.";
    draw_cluster_login(c,"https://cluster.example.invalid:6443",login,false,true);
    if(!save(c,base+"/cluster-login-sso.ppm"))return 1;
    LiveQuery lq{"demo-dev",ResourceKind::Pods,false,true};LiveState ls;
    ls.phase=LivePhase::Ready;ls.http=200;ls.number=1;ls.page.names={"demo-api-6c77","demo-worker-5fdf","demo-web-748f"};ls.page.continuation="fictional";
    draw_cluster_live(c,"https://cluster.example.invalid:6443",lq,ls,0);
    if(!save(c,base+"/cluster-live-resources.ppm"))return 1;
    draw_cluster_live(c,"https://cluster.example.invalid:6443",lq,ls,0,"api");
    if(!save(c,base+"/cluster-live-filter.ppm"))return 1;
    draw_cluster_live(c,"https://cluster.example.invalid:6443",lq,ls,0,"no-match");
    if(!save(c,base+"/cluster-live-filter-empty.ppm"))return 1;
    lq.projects=true;ls.page.names={"demo-dev","demo-pre","demo-prod"};ls.page.continuation.clear();
    draw_cluster_live(c,"https://cluster.example.invalid:6443",lq,ls,0);
    if(!save(c,base+"/cluster-live-projects.ppm"))return 1;
    lq.projects=false;ls={};ls.phase=LivePhase::Forbidden;ls.http=403;
    draw_cluster_live(c,"https://cluster.example.invalid:6443",lq,ls,0);
    if(!save(c,base+"/cluster-live-denied.ppm"))return 1;
    DetailState ds;ds.phase=LivePhase::Ready;ds.http=200;ds.name="demo-api-6c77";
    lq.kind=ResourceKind::Pods;ds.fields={{"Name",ds.name},{"Ready","2/2"},{"Status","Running"},{"Restarts","0"},{"Age","2h"}};
    draw_cluster_detail(c,lq,ds,0);
    if(!save(c,base+"/cluster-live-pod-detail.ppm"))return 1;
    lq.kind=ResourceKind::Deployments;ds.name="demo-api";ds.fields={{"Name",ds.name},{"Ready","2/2"},{"Up-to-date","2"},{"Available","2"},{"Age","3d"}};
    draw_cluster_detail(c,lq,ds,0);
    if(!save(c,base+"/cluster-live-deployment-detail.ppm"))return 1;
    lq.kind=ResourceKind::PVCs;ds.name="demo-cache";ds.fields={{"Name",ds.name},{"Status","Bound"},{"Volume","demo-volume"},{"Capacity","5Gi"},{"Access Modes","RWO"},{"StorageClass","demo-storage"},{"Age","3d"}};
    draw_cluster_detail(c,lq,ds,2);
    if(!save(c,base+"/cluster-live-pvc-detail.ppm"))return 1;
    lq.kind=ResourceKind::Secrets;ds={};ds.name="demo-secret";ds.http=403;ds.phase=LivePhase::Forbidden;
    draw_cluster_detail(c,lq,ds,0);
    if(!save(c,base+"/cluster-live-detail-denied.ppm"))return 1;
    GitHubState gh;
    draw_github(c,"demo-owner/demo-repo",gh);
    if(!save(c,base+"/github.ppm"))return 1;
    gh.complete=true;gh.status=200;gh.message="Illustrative desktop result / no request made.";
    gh.repo={"demo-owner/demo-repo","Example repository for a DevOps workspace.","main","C++","42","8","3"};
    draw_github(c,"demo-owner/demo-repo",gh);
    if(!save(c,base+"/github-result.ppm"))return 1;
    GitHubState auth;
    draw_github(c,"demo-owner/private-example",auth,"Token loaded / not verified");
    if(!save(c,base+"/github-session.ppm"))return 1;
    auth.status=401;auth.message="Authentication rejected. Remove or replace token.";
    draw_github(c,"demo-owner/private-example",auth,"Token loaded / RAM only");
    if(!save(c,base+"/github-auth-error.ppm"))return 1;
    GitHubState actions;
    draw_actions(c,"demo-owner/demo-repo",actions,0);
    if(!save(c,base+"/actions.ppm"))return 1;
    actions.complete=true;actions.status=200;actions.message="Illustrative desktop result / no request made.";
    actions.workflows.total="26";
    actions.workflows.items={
        {"Build and test","main","26","push","completed","success","2024-12-01T14:00:00Z","2024-12-01T14:04:36Z","123456789"},
        {"Release preview","feature/demo","25","pull_request","in_progress","","2024-12-01T13:55:00Z","2024-12-01T13:55:30Z","123456790"},
        {"Build matrix","main","24","push","completed","failure","2024-12-01T13:00:00Z","2024-12-01T13:04:36Z","123456791"},
        {"Build and test","main","23","push","completed","success","2024-12-01T12:00:00Z","2024-12-01T12:03:02Z","123456792"},
        {"Publish docs","docs","22","push","completed","cancelled","2024-12-01T11:30:00Z","2024-12-01T11:30:40Z","123456793"}};
    draw_actions(c,"demo-owner/demo-repo",actions,0);
    if(!save(c,base+"/actions-result.ppm"))return 1;
    draw_actions(c,"demo-owner/demo-repo",actions,2);
    if(!save(c,base+"/actions-failure.ppm"))return 1;
    draw_actions(c,"demo-owner/demo-repo",actions,0,"Public / no token",RunFilter::NeedsReview);
    if(!save(c,base+"/actions-filter.ppm"))return 1;
    GitHubState jobs;
    draw_jobs(c,"demo-owner/demo-repo",actions.workflows.items[2],jobs,0,0);
    if(!save(c,base+"/jobs.ppm"))return 1;
    jobs.complete=true;jobs.status=200;jobs.message="Illustrative desktop result / no request made.";
    jobs.jobs.total="3";
    jobs.jobs.items={
        {"Linux / build","completed","success","2024-12-01T13:00:00Z","2024-12-01T13:04:36Z",{
            {"Set up job","1","completed","success","2024-12-01T13:00:00Z","2024-12-01T13:00:12Z"},
            {"Checkout","2","completed","success","2024-12-01T13:00:12Z","2024-12-01T13:00:30Z"},
            {"Compile","3","completed","success","2024-12-01T13:00:30Z","2024-12-01T13:03:36Z"},
            {"Unit tests","4","completed","success","2024-12-01T13:03:36Z","2024-12-01T13:04:25Z"},
            {"Cleanup","5","completed","success","2024-12-01T13:04:25Z","2024-12-01T13:04:36Z"}}},
        {"Windows / build","completed","failure","2024-12-01T13:00:00Z","2024-12-01T13:02:00Z",{
            {"Set up job","1","completed","success","2024-12-01T13:00:00Z","2024-12-01T13:00:10Z"},
            {"Compile","2","completed","failure","2024-12-01T13:00:10Z","2024-12-01T13:02:00Z"},
            {"Unit tests","3","completed","skipped","",""}}},
        {"Package artifacts","completed","skipped","","",{}}};
    draw_jobs(c,"demo-owner/demo-repo",actions.workflows.items[2],jobs,0,2);
    if(!save(c,base+"/jobs-result.ppm"))return 1;
    draw_jobs(c,"demo-owner/demo-repo",actions.workflows.items[2],jobs,1,1);
    if(!save(c,base+"/jobs-failure.ppm"))return 1;
    jobs.jobs.items[0].status="in_progress";jobs.jobs.items[0].conclusion="";
    for(size_t n=2;n<jobs.jobs.items[0].steps.size();++n){
        auto& step=jobs.jobs.items[0].steps[n];step.status=n==2?"in_progress":"queued";step.conclusion="";step.completed="";
        if(n>2)step.started="";
    }
    draw_jobs(c,"demo-owner/demo-repo",actions.workflows.items[1],jobs,0,2);
    if(!save(c,base+"/jobs-progress.ppm"))return 1;
    DiagnosticSnapshot diag;
    draw_diagnostics(c,true,true,"Not checked (Y to refresh)",diag);
    if(!save(c,base+"/diagnostics.ppm")) return 1;
    diag.state=CheckState::Complete;diag.dns_ms=24;diag.tcp_ms=61;diag.tls_ms=139;diag.total_ms=204;diag.http_status=200;diag.curl_code=0;diag.phase="Complete";
    diag.message="Illustrative desktop result. Certificate and hostname verified.";
    draw_diagnostics(c,true,true,"Local IPv4: 192.0.2.20",diag);
    if(!save(c,base+"/diagnostics-success.ppm")) return 1;
    diag=DiagnosticSnapshot{};diag.state=CheckState::Failed;diag.dns_ms=26;diag.tcp_ms=58;diag.total_ms=168;diag.curl_code=60;diag.phase="Failed";diag.message="Illustrative desktop result. Certificate validation failed.";
    draw_diagnostics(c,true,true,"Local IPv4: 192.0.2.20",diag);
    if(!save(c,base+"/diagnostics-failure.ppm")) return 1;
    std::deque<Entry> log{{"DevOpsNX2 0.3.1",green},{"Native Switch 2 DevOps workspace",ink},{"Desktop UI preview; no network request made.",muted},{"nx2> providers",green}};
    for(const auto& line:dispatch("providers").lines) log.push_back({line,ink});
    draw_terminal(c,0,"PREVIEW",log,0,"PROFILE: Demo cloud");
    if(!save(c,base+"/terminal.ppm")) return 1;
    CommandPalette palette;
    palette.open(3);
    palette.move(1);
    draw_command_palette(c,palette);
    if(!save(c,base+"/command-palette.ppm")) return 1;
    palette.search("oc ");
    draw_command_palette(c,palette);
    if(!save(c,base+"/command-search.ppm")) return 1;
    palette.remember("net");palette.remember("tls");palette.remember("aws sts get-caller-identity");palette.remember("oc project -q");
    palette.open(7);
    draw_command_palette(c,palette);
    if(!save(c,base+"/command-history.ppm")) return 1;
    ProfileBrowser browser; browser.select_index(profiles,1);
    draw_profiles(c,profiles,browser,"Demo cloud","",false,{},0,false);
    if(!save(c,base+"/profiles.ppm")) return 1;
    draw_profiles(c,profiles,browser,"Demo cloud","",true,{"Demo cluster","OpenShift","prod","cluster.example.invalid",6443},3,false);
    if(!save(c,base+"/profile-editor.ppm")) return 1;
    browser.set_filter(2);
    draw_profiles(c,profiles,browser,"Demo cloud","",false,{},0,false);
    if(!save(c,base+"/profiles-aws.ppm")) return 1;
    draw_profiles(c,profiles,browser,"Demo cloud","",false,{},0,true);
    if(!save(c,base+"/profile-delete.ppm")) return 1;
    draw_environments(c,profiles,3,false,"");
    if(!save(c,base+"/environments.ppm")) return 1;
    browser.set_filter(0);browser.set_environment(profiles,"prod");
    draw_profiles(c,profiles,browser,"Demo cluster","",false,{},0,false);
    if(!save(c,base+"/profiles-production.ppm")) return 1;
    draw_ssh(c,"192.168.10.20","SHA256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",2,"PREVIEW",
        {"Fictional example. Obtain the actual fingerprint independently.","No connection made in this desktop render."},true);
    if(!save(c,base+"/ssh-check.ppm")) return 1;
    draw_ssh(c,"192.168.10.20","SHA256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",2,"VERIFIED",
        {"DESKTOP PREVIEW - fictional address and fingerprint.",
         "Host key matched the trusted SHA256 fingerprint.",
         "Key exchange: curve25519-sha256",
         "Host-key algorithm: ssh-ed25519",
         "No authentication attempted."},true,127);
    if(!save(c,base+"/ssh-verified.ppm")) return 1;
    draw_ssh(c,"192.168.10.20","SHA256:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA",2,"MISMATCH",
        {"DESKTOP PREVIEW - fictional address and fingerprint.",
         "Host-key mismatch. Connection closed without authentication.",
         "No trust was saved. Check the fingerprint through a trusted channel."},true,171);
    if(!save(c,base+"/ssh-mismatch.ppm")) return 1;
    draw_catalog(c,0,1);
    if(!save(c,base+"/catalog-aws.ppm")) return 1;
    draw_catalog(c,2,1);
    if(!save(c,base+"/catalog-openshift.ppm")) return 1;
}
