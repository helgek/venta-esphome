#pragma once
// Just enough of ESPHome's web server for dashboard_log_b138.h: who asks for which address, and where a log line goes.
#include <cstddef>
#include <cstdint>
#include <string>
struct AsyncWebServerRequest{static constexpr size_t URL_BUF_SIZE=8;std::string url;std::string url_to(char*)const{return url;}};
struct AsyncWebHandler{virtual ~AsyncWebHandler()=default;virtual bool canHandle(AsyncWebServerRequest*)const=0;};
namespace esphome::web_server_base{struct Base{AsyncWebHandler *first=nullptr;void add_handler_without_auth(AsyncWebHandler *h){first=h;}};inline Base base;inline Base *global_web_server_base=&base;}
namespace esphome::web_server{struct WebServer{void(*to)(const char*,size_t)=nullptr;void on_log(uint8_t,const char*,const char *t,size_t n){if(to)to(t,n);}};}
