#include "cluster_login.hpp"
#include "cluster_review.hpp"
#include "cloud_connection.hpp"
#include <cassert>
#include <iostream>
using namespace devops;
int main(){
    assert(login_origin("https://id.example.invalid:443/oauth/device")=="https://id.example.invalid:443");
    assert(!valid_login_url("http://id.example.invalid/device"));
    assert(!valid_login_url("https://id.example.invalid@evil.invalid/device"));
    assert(!valid_login_url("https://id.example.invalid/device?other=1"));
    assert(!valid_login_url("https://id.example.invalid/a/../device"));
    std::string t;
    std::string origin="https://oauth.example.invalid";
    assert(parse_oauth_redirect(origin+"/oauth/token/implicit#access_token=synthetic-token&token_type=Bearer",origin,t)&&t=="synthetic-token");
    assert(!parse_oauth_redirect("https://other.invalid/oauth/token/implicit#access_token=synthetic-token&token_type=Bearer",origin,t));
    assert(!parse_oauth_redirect(origin+"/oauth/token/implicit#access_token=one&access_token=two&token_type=Bearer",origin,t));
    assert(!parse_oauth_redirect(origin+"/oauth/token/implicit#access_token=one&token_type=Bearer&error=denied",origin,t));
    DeviceGrant d;
    assert(parse_device_grant(R"({"device_code":"synthetic-code","user_code":"DEMO-CODE","verification_uri":"https://id.example.invalid/device","expires_in":900,"interval":5})",d));
    assert(d.expires==900&&d.interval==5&&d.user_code=="DEMO-CODE");
    assert(!parse_device_grant(R"({"device_code":"x","user_code":"y","verification_uri":"http://id.example.invalid","expires_in":900})",d));
    assert(parse_device_token(R"({"error":"authorization_pending"})",true,t)==DeviceResult::Pending);
    assert(parse_device_token(R"({"error":"slow_down"})",true,t)==DeviceResult::Slow);
    assert(parse_device_token(R"({"token_type":"Bearer","id_token":"synthetic.id.token","access_token":"synthetic-access"})",true,t)==DeviceResult::Token&&t=="synthetic.id.token");
    assert(parse_device_token(R"({"token_type":"Bearer","access_token":"synthetic-access"})",false,t)==DeviceResult::Token&&t=="synthetic-access");
    assert(parse_device_token(R"({"token_type":"Bearer","access_token":"synthetic-access"})",true,t)==DeviceResult::Failed);
    assert(parse_device_token(R"({"token_type":"Bearer","access_token":"synthetic-access","error":"denied"})",false,t)==DeviceResult::Failed);
    CloudConnection azure;azure.provider=CloudProvider::Azure;azure.profile="Lab Azure";
    azure.tenant="00000000-0000-0000-0000-000000000001";
    azure.client="00000000-0000-0000-0000-000000000002";
    const auto endpoints=azure_device_endpoints(azure);
    assert(endpoints.valid()&&endpoints.authorization=="https://login.microsoftonline.com/00000000-0000-0000-0000-000000000001/oauth2/v2.0/devicecode");
    assert(endpoints.token=="https://login.microsoftonline.com/00000000-0000-0000-0000-000000000001/oauth2/v2.0/token");
    auto wrong=azure;wrong.tenant="common";assert(!azure_device_endpoints(wrong).valid());
    wrong=azure;wrong.client="https://invalid.example";assert(!azure_device_endpoints(wrong).valid());
    wrong=azure;wrong.profile.clear();assert(!azure_device_endpoints(wrong).valid());
    wrong=azure;wrong.provider=CloudProvider::AWS;assert(!azure_device_endpoints(wrong).valid());
    assert(parse_azure_device_grant(R"({"device_code":"synthetic-code","user_code":"DEMO-CODE","verification_uri":"https://microsoft.com/devicelogin","expires_in":900,"interval":5})",d));
    for(auto uri:{"https://example.invalid/devicelogin","https://microsoft.com.example.invalid/devicelogin","https://microsoft.com/devicelogin?code=demo","https://microsoft.com/other"}){
        std::string response=std::string(R"({"device_code":"synthetic","user_code":"DEMO","verification_uri":")")+uri+R"(","expires_in":900})";
        assert(!parse_azure_device_grant(response,d)&&d.user_code=="DEMO-CODE");
    }
    assert(!parse_azure_device_grant(R"({"device_code":"synthetic","user_code":"code!","verification_uri":"https://microsoft.com/devicelogin","expires_in":900})",d));
    ClusterLogin azure_check;
    azure_check.azure_check_start(azure,nullptr);
    assert(azure_check.view().phase==LoginPhase::Failed&&!azure_check.busy());
    assert(azure_check.view().user_code.empty()&&azure_check.view().verification_uri.empty());
    azure_check.azure_check_start(wrong,nullptr);
    assert(azure_check.view().phase==LoginPhase::Failed&&!azure_check.busy());
    azure_check.clear();assert(azure_check.view().phase==LoginPhase::Idle);
    ClusterLogin login;login.password_probe(origin,"demo-user",nullptr);
    assert(login.view().phase==LoginPhase::Failed&&!login.busy());
    login.device_start("https://one.invalid/device","https://two.invalid/token","demo-client","openid",true,nullptr);
    assert(login.view().phase==LoginPhase::Failed&&!login.busy());
    login.device_start("https://one.invalid/device","https://one.invalid/token","demo-client","openid",true,nullptr);
    assert(login.view().phase==LoginPhase::Failed&&!login.busy());
    login.select(LoginMethod::Token);assert(login.view().phase==LoginPhase::Idle);
    ClusterReview review;assert(review.configure("cluster.example.invalid",6443));
    std::string jwt(3000,'a');assert(review.set_token(jwt.data(),jwt.size()));review.remove_token();assert(!review.has_token());
    std::cout<<"Cluster login method, origin, OAuth response, device code and fail-closed fixtures passed\n";
}
