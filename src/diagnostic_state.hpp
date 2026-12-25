#pragma once
#include <string>
namespace devops {
enum class CheckState { Idle, Running, Complete, Failed, Cancelled, Unavailable };
// Times are cumulative milliseconds from the request start. -1 means unavailable.
struct DiagnosticSnapshot {
    CheckState state=CheckState::Idle;
    long dns_ms=-1,tcp_ms=-1,tls_ms=-1,total_ms=-1,http_status=0;
    int curl_code=-1;
    std::string phase="Not started",message;
};
}
