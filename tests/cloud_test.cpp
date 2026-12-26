#include "cloud_inventory.hpp"
#include "cloud_connection.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace devops;
int main(int argc,char** argv){
    assert(argc==2||argc==4);
    const auto p=CloudProvider::AWS;
    const std::string header="DEVOPSNX2_CLOUD_V1\tAWS\tDemo cloud\n";
    const std::string row="EC2\tdemo-api\teu-west-1\tRunning\n";
    CloudSnapshot s;std::string notice;
    assert(parse_cloud_inventory(header+row,p,"Demo cloud",s,notice)&&s.items.size()==1&&!s.demo);
    assert(!parse_cloud_inventory(header+row,CloudProvider::Azure,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(header+row,p,"Other",s,notice));
    assert(!parse_cloud_inventory(header+row+row,p,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(header+"IAM\tdemo\teu-west-1\tRunning\n",p,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(header+"EC2\tdemo\teu-west-1\tRunning\textra\n",p,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(header+"EC2\tdemo/secret\teu-west-1\tRunning\n",p,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(header+"EC2\tdemo\teu-west-1\tOK\n",p,"Demo cloud",s,notice));
    assert(!parse_cloud_inventory(std::string(cloud_snapshot_limit+1,'x'),p,"Demo cloud",s,notice));
    assert(s.items.size()==1);
    std::string lots=header;for(size_t i=0;i<cloud_row_limit+1;++i)lots+="EC2\tdemo-"+std::to_string(i)+"\teu-west-1\tRunning\n";
    assert(!parse_cloud_inventory(lots,p,"Demo cloud",s,notice));
    {std::ofstream f(argv[1]);f<<header<<row;}
    assert(load_cloud_inventory(argv[1],p,"Demo cloud",s,notice));
    if(argc==4){
        for(int i=2;i<4;++i){
            auto provider=i==2?CloudProvider::AWS:CloudProvider::Azure;
            std::string profile=std::string("Demo ")+cloud_provider_name(provider);
            CloudSnapshot exported;
            assert(load_cloud_inventory(argv[i],provider,profile,exported,notice));
            const auto kinds=cloud_kinds(provider);
            assert(exported.items.size()==5&&!exported.demo);
            for(size_t j=0;j<exported.items.size();++j){
                assert(exported.items[j].kind==kinds[j+1]);
                assert(exported.items[j].state=="Unknown");
                assert(exported.items[j].location=="demo-region");
            }
        }
        std::cout<<"Cloud exporter: both provider snapshots accepted by native parser\n";
    }
    CloudBrowser b;b.replace(demo_cloud(CloudProvider::AWS));assert(b.snapshot().demo&&b.rows().size()==6);
    b.move_kind(1);assert(b.rows().size()==2);b.move(1);assert(b.selected()==1);b.move_kind(1);assert(b.rows().size()==1&&b.selected()==0);
    b.replace(demo_cloud(CloudProvider::Azure));assert(b.rows().size()==6&&b.snapshot().provider==CloudProvider::Azure);
    b.move(-1);assert(b.selected()==5);
    assert(b.search("WEST")&&b.rows().size()==6&&b.selected()==0);
    b.next_state();assert(b.rows().size()==1&&b.rows()[0]->name=="demo-db");
    assert(b.search("DEMO-DB")&&b.rows().size()==1);
    assert(!b.search("bad value")&&!b.search(std::string(97,'x'))&&b.query()=="DEMO-DB");
    b.move_kind(1);b.move(-1);assert(b.rows().empty()&&b.selected()==0);
    b.reset_filters();assert(!b.filtered()&&b.rows().size()==6);
    for(int i=0;i<7;++i)b.next_state();
    assert(!b.filtered()&&b.search("api")&&b.rows().size()==1);
    assert(b.search("")&&b.rows().size()==6);
    b.search("db");b.next_state();b.replace(demo_cloud(p));assert(!b.filtered());
    assert(parse_cloud_inventory(header,p,"Demo cloud",s,notice)&&s.items.empty());
    b.replace(s);b.move(1);assert(b.rows().empty()&&b.selected()==0);
    assert(!b.inspect());b.move_page(1);assert(b.selected()==0);
    b.replace(demo_cloud(p));assert(b.inspect());b.move_page(1);
    assert(b.selected()==4&&b.inspecting());b.move_page(1);assert(b.selected()==4);
    b.move_page(-1);assert(b.selected()==0);b.close_detail();
    assert(b.search("demo")&&b.inspect());b.move(1);b.close_detail();
    assert(!b.inspecting()&&b.query()=="demo"&&b.selected()==1);
    assert(b.inspect());b.replace(s);assert(!b.inspecting());
    assert(valid_azure_group("lab-rg")&&!valid_azure_group("../other")&&!valid_azure_group("x?api-version=bad"));
    const std::string sub="00000000-0000-0000-0000-000000000001";
    assert(azure_group_url(sub,"lab-rg")=="https://management.azure.com/subscriptions/"+sub+"/resourceGroups/lab-rg/resources?api-version=2021-04-01&$top=50");
    assert(azure_group_url("bad","lab").empty()&&azure_group_url(sub,"..").empty());
    AzureReadView live;
    assert(parse_azure_resource_page(R"({"value":[{"name":"demo","type":"Microsoft.Compute/virtualMachines","location":"westeurope","properties":{"ignored":"PRIVATE_FIXTURE"}}],"nextLink":"https://ignored.invalid/next"})",live));
    assert(live.partial&&live.rows.size()==1&&live.rows[0].name=="demo");
    assert(!parse_azure_resource_page(R"({"value":[{"name":"demo","type":"type","location":"west","name":"duplicate"}]})",live)&&live.rows.size()==1);
    assert(parse_azure_resource_page(R"({"value":[]})",live)&&live.rows.empty());
    assert(azure_token_lifetime(R"({"expires_in":3600})")==600&&azure_token_lifetime(R"({"expires_in":30})")==25);
    assert(!azure_token_lifetime(R"({"expires_in":0})")&&!azure_token_lifetime(R"({"expires_in":60,"expires_in":90})"));
    CloudConnection cfg;cfg.profile="Demo cloud";cfg.region="eu-west-1";
    assert(cloud_config_ready(cfg));
    assert(cloud_endpoint(cfg,CloudEndpoint::Identity)=="https://oidc.eu-west-1.amazonaws.com/");
    assert(cloud_endpoint(cfg,CloudEndpoint::ControlPlane)=="https://sts.eu-west-1.amazonaws.com/");
    cfg.region="evil.example";assert(!cloud_config_ready(cfg)&&cloud_endpoint(cfg,CloudEndpoint::Identity).empty());
    cfg.provider=CloudProvider::Azure;
    assert(cloud_endpoint(cfg,CloudEndpoint::Identity)=="https://login.microsoftonline.com/");
    assert(cloud_endpoint(cfg,CloudEndpoint::ControlPlane)=="https://management.azure.com/");
    assert(!cloud_config_ready(cfg));
    cfg.tenant="00000000-0000-0000-0000-000000000001";cfg.client="00000000-0000-0000-0000-000000000002";
    assert(cloud_config_ready(cfg)&&!valid_cloud_guid("00000000-0000-0000-0000-000000000000")&&!valid_cloud_guid("https://example.invalid"));
    cfg.profile.clear();assert(cloud_endpoint(cfg,CloudEndpoint::Identity).empty());
    CloudPreflightResults results;DiagnosticSnapshot r;r.state=CheckState::Complete;r.http_status=401;
    results.set(CloudEndpoint::Identity,r);r.state=CheckState::Failed;results.set(CloudEndpoint::ControlPlane,r);
    assert(results.get(CloudEndpoint::Identity).state==CheckState::Complete&&results.get(CloudEndpoint::Identity).http_status==401);
    assert(results.get(CloudEndpoint::ControlPlane).state==CheckState::Failed);
    results.clear();assert(results.get(CloudEndpoint::Identity).state==CheckState::Idle&&results.get(CloudEndpoint::ControlPlane).state==CheckState::Idle);
    std::cout<<"Cloud inventory: profile binding, bounded imports, row validation and navigation passed\n";
}
