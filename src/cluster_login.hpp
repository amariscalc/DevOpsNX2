#pragma once
#include "cluster_login_view.hpp"
#include "cloud_connection.hpp"
#include <chrono>
#include <string>
#include <curl/curl.h>
namespace devops {
class ClusterReview;
struct CloudConnection;
bool valid_login_url(const std::string&);
std::string login_origin(const std::string&);
bool valid_login_token(const char*,size_t);
bool parse_oauth_redirect(const std::string& location,const std::string& origin,std::string& token);
struct DeviceGrant {std::string device_code,user_code,verification_uri;unsigned expires=0,interval=5;};
bool parse_device_grant(const std::string&,DeviceGrant&);
bool parse_azure_device_grant(const std::string&,DeviceGrant&);
enum class DeviceResult { Token, Pending, Slow, Failed };
DeviceResult parse_device_token(const std::string&,bool id_token,std::string&);
class ClusterLogin {
public:
    ClusterLogin()=default;
    ~ClusterLogin(){clear();}
    ClusterLogin(const ClusterLogin&)=delete;
    ClusterLogin& operator=(const ClusterLogin&)=delete;
    const LoginView& view()const{return view_;}
    bool busy()const;
    void select(LoginMethod);
    void clear();
    void cancel();
    void password_probe(const std::string& origin,const std::string& user,const char* ca);
    void password_submit(const char* password,size_t size,const char* ca);
    void device_start(const std::string& authorization,const std::string& token_endpoint,const std::string& client,const std::string& scope,bool id_token,const char* ca);
    void device_poll(const char* ca);
    void tick(ClusterReview&);
    // Azure: scoped, RAM-only, short-lived ARM read session.
    void azure_check_start(const CloudConnection&,const char* ca);
    void tick_azure_check();
    void azure_read_group(const std::string& subscription,const std::string& group,const char* ca);
    void azure_reset_results(){azure_view_={};}
    const AzureReadView& azure_view()const{return azure_view_;}
    void azure_move(int delta);

private:
    using Clock=std::chrono::steady_clock;
    void cleanup_request();
    void tick_impl(ClusterReview*);
    void clear_grant();
    void fail(const char*);
    void begin(const std::string& url,const char* ca,LoginPhase,const std::string& post={},const char* password=nullptr,bool arm_read=false);
    static size_t receive(char*,size_t,size_t,void*);
    static size_t header(char*,size_t,size_t,void*);
    LoginView view_;
    std::string username_,body_,location_,payload_,token_endpoint_,client_;
    DeviceGrant grant_;
    std::string azure_token_; AzureReadView azure_view_;
    Clock::time_point azure_expiry_{};
    Clock::time_point expiry_{},next_poll_{};
    bool basic_=false,location_seen_=false,id_token_=false,azure_check_=false;
    CURL* easy_=nullptr;CURLM* multi_=nullptr;curl_slist* headers_=nullptr;bool attached_=false;
};
}
