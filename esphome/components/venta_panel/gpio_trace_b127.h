#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
namespace venta_b127 {
struct Trace {
  struct Edge { uint64_t ms; uint8_t mask; };
  std::array<Edge,16> ring{};
  uint64_t start=0,last=0,last_match=0,attempts=0,matched=0,gaps=0,changes=0;
  uint64_t low13=0,low35=0;
  uint8_t current=255,seen_low=0,seen_high=0;
  unsigned next=0,size=0;
  bool active=false,started=false;
  bool running_ok=false; // B137: the fan may turn, keep observing
  const char* status="waiting";
  void edge(uint64_t ms,uint8_t m){
    ring[next]={ms,m}; next=(next+1)%ring.size();if(size<ring.size())++size;++changes;
  }
  void stop(const char *why){active=false;current=255;status=why;}
  void begin(uint64_t now){if(started)return;started=active=true;start=last=now;status="active";}
  void observe(uint64_t now,std::optional<uint8_t> v){
    if(!active)return;
    if(now<last){stop("clock_fault");return;}
    if(attempts&&now==last)return;
    if(now-last>100){++gaps;edge(now-start,255);current=255;}
    last=now;++attempts;
    if(!v||*v>63){++gaps;if(current!=255||changes==0)edge(now-start,255);current=255;return;}
    const auto m=*v;
    ++matched;last_match=now;
    if(current!=m||changes==0)edge(now-start,m);
    current=m;seen_low|=m;seen_high|=static_cast<uint8_t>(~m)&63;
    if(m&16)++low13;
    if(m&32)++low35;
    if((m&15)&&!running_ok)stop("nonstandby");
  }
  uint8_t fresh(uint64_t now) const {return active&&attempts&&now>=last&&now-last<=100?current:255;}
  // One edge between two reads is not a lost input (device test 2026-12-23: 2 in 18 minutes).
  bool alive(uint64_t now)const{return active&&matched&&now>=last_match&&now-last_match<=300;}
  static char level(uint8_t m,unsigned bit){return m<=63?((m&(1u<<bit))?'L':'H'):'?';}
  std::string snapshot(uint64_t now)const {
    char b[220]{};
    const auto m=fresh(now);
    snprintf(b,sizeof(b),"B127,1,%s,%llu,%llu,%llu,%llu,%u,%u,%u,%llu,%llu,%llu,%c%c%c%c%c%c",
      status,(unsigned long long)(started&&now>=start?now-start:0),
      (unsigned long long)attempts,(unsigned long long)matched,(unsigned long long)gaps,
      unsigned(m),unsigned(seen_low),unsigned(seen_high),(unsigned long long)changes,
      (unsigned long long)low13,(unsigned long long)low35,
      level(m,0),level(m,1),level(m,2),level(m,3),level(m,4),level(m,5));
    std::string out(b);
    for(unsigned i=size>6?size-6:0;i<size;++i){
      const auto &e=ring[(next+ring.size()-size+i)%ring.size()];
      out+=";"+std::to_string(e.ms)+":"+std::to_string(e.mask);
    }
    return out;
  }
};
}


namespace venta_b127 {
// Single initialization, no retry and no sampling after loss of qualification.
// The caller provides only the existing cached recovery state and read-only IO.
struct Capture {
  Trace trace;
  bool attempted=false;
  template<class Configure>
  void init(uint64_t now,bool qualified,Configure configure){
    if(attempted)return;
    attempted=true;
    if(!qualified){trace.stop("denied");return;}
    if(!configure()){trace.stop("init_failed");return;}
    trace.begin(now);
  }
  template<class Read>
  void tick(uint64_t now,bool qualified,Read read){
    if(!trace.active)return;
    if(!qualified){trace.stop("guard_lost");return;}
    trace.observe(now,read());
  }
  std::string snapshot(uint64_t now) const {return trace.snapshot(now);}
};
}
