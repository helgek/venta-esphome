#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
namespace esphome::logger{struct Logger{std::atomic<uint8_t> level{3};void(*to)(uint8_t,const char*,const char*)=nullptr;
  void set_log_level(uint8_t l){level=l;}uint8_t get_log_level(){return level;}
  template<class...A> void write(uint8_t l,char c,const char*tag,const char*f,A...a){if(l>level||!to)return;char b[400];const int n=std::snprintf(b,sizeof(b),"\033[0;32m[%c][%s:1]: ",c,tag);std::snprintf(b+n,sizeof(b)-size_t(n),f,a...);to(l,tag,b);}};
inline Logger instance;inline Logger*global_logger=&instance;}
