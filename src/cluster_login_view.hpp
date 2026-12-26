#pragma once
#include <string>
namespace devops {
enum class LoginMethod { Token, Password, Device };
enum class LoginPhase { Idle, Probing, PasswordRequired, SigningIn, DeviceStarting, DeviceWaiting, DevicePolling, AzureReading, Ready, Failed };
struct LoginView {
    LoginMethod method=LoginMethod::Token;
    LoginPhase phase=LoginPhase::Idle;
    std::string authority,verification_uri,user_code,message;
};
inline const char* login_method(LoginMethod m){return m==LoginMethod::Password?"Username / Password":m==LoginMethod::Device?"SSO / OIDC device code":"Access token";}
}
