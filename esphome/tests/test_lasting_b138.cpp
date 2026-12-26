// Permanent operation: when the next start may be this firmware, and when never.
#include "lasting_b138.h"
#include <cstdio>
#include <cstdlib>
using namespace venta_b138;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
struct Port {bool own=false,ok=true;int calls=0;uint64_t run=0;bool select_own(){++calls;if(ok)own=true;return ok;}bool select_original(){++calls;if(ok)own=false;return ok;}void run_for(uint64_t t){run=t;}};
int main(){
  auto go=[](Lasting &l,Port &p,CrashCount &c,uint32_t &t,uint32_t ms,bool good=true,bool still=true){for(uint32_t i=0;i<ms;i+=100)l.tick(p,c,good,still,t+=100);};
  for(uint32_t t0:{0u,0xffff8000u}){uint32_t t=t0;CrashCount c{};
    for(Stay s:{Stay::Trial,Stay::Day}){Lasting l;Port p;CHECK(l.begin({s,Reset::PowerOn,true},c)==Start::Guarded);l.started(false,0);go(l,p,c,t,200000);CHECK(!p.calls&&!p.own&&p.run==(s==Stay::Day?day_ms:trial_ms));}
    {Lasting l;Port p;CHECK(l.begin({Stay::Lasting,Reset::PowerOn,false},c)==Start::Guarded);l.started(false,0); // new build
     go(l,p,c,t,59000);CHECK(!p.own&&l.state()==StayState::Checking);go(l,p,c,t,100,false);go(l,p,c,t,59000);CHECK(!p.own);go(l,p,c,t,2000,true,false);CHECK(!p.own&&l.state()==StayState::Waiting);go(l,p,c,t,200);CHECK(p.own&&l.on()&&p.run==lasting_ms&&p.calls==1);
     go(l,p,c,t,500000,false);CHECK(p.own&&p.calls==1); // a later fault alone changes nothing
     l.choose(Stay::Day);go(l,p,c,t,1000,true,false);CHECK(p.own);go(l,p,c,t,200);CHECK(!p.own&&p.run==day_ms);l.choose(Stay::Trial);go(l,p,c,t,200);CHECK(p.run==trial_ms&&!p.own);}
    {Lasting l;Port p;p.own=true;CHECK(l.begin({Stay::Lasting,Reset::PowerOn,true},c)==Start::Normal);l.started(true,0);go(l,p,c,t,200);CHECK(l.on()&&!p.calls&&p.run==lasting_ms&&l.state()==StayState::On);}
    {Lasting l;Port p;p.ok=false;l.begin({Stay::Lasting,Reset::PowerOn,false},c);l.started(false,0);go(l,p,c,t,600000);CHECK(p.calls==3&&!p.own&&l.state()==StayState::Failed);l.choose(Stay::Trial);l.choose(Stay::Lasting);p.ok=true;go(l,p,c,t,200);CHECK(p.own);}
    // crash, crash, crash
    {CrashCount k{};{Lasting l;CHECK(l.begin({Stay::Lasting,Reset::Crash,true},k)==Start::Guarded);Port p;l.started(false,0);go(l,p,k,t,61000);CHECK(p.own);} // healthy again, but the count stays
     {Lasting l;CHECK(l.begin({Stay::Lasting,Reset::Crash,true},k)==Start::Guarded);}
     {Lasting l;Port p;CHECK(l.begin({Stay::Lasting,Reset::Crash,true},k)==Start::GiveUp&&l.given_up());l.started(false,0);go(l,p,k,t,100000);CHECK(!p.calls&&!p.run);}
     k={};for(int i=0;i<9;++i){Lasting l;Port p;CHECK(l.begin({Stay::Lasting,Reset::Crash,true},k)==Start::Guarded);l.started(false,0);go(l,p,k,t,661000);CHECK(k.get()==0);}} // far apart
    {CrashCount k{};for(int i=0;i<5;++i){Lasting l;CHECK(l.begin({Stay::Trial,Reset::Crash,true},k)==Start::Guarded&&!l.given_up());}}
  }
  { // button in Home Assistant
    ReturnAsk a;uint32_t n=4294967000u; // also across the clock overflow
    CHECK(!a.press(false,n)&&!a.open(n));CHECK(!a.press(true,n)&&a.open(n));CHECK(!a.press(true,n+300)&&a.open(n+300));
    CHECK(a.press(true,n+5000)&&!a.open(n+5000));CHECK(!a.press(true,n+9000));CHECK(!a.open(n+9000+60000)&&!a.press(true,n+69001));
    CHECK(!a.press(false,n+72000)&&!a.press(true,n+74000)&&a.press(true,n+76000));
  }
  std::puts("lasting_b138 PASS");
}
