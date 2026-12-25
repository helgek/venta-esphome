#include "../components/venta_panel/checked_motor_port.h"
#include <cassert>
#include <iostream>
#include <string>
#include <vector>
using namespace esphome::venta_panel;
using pulse_output::Line;
using motor_adapter::Delivery;
using fan_model::Intent;
using fan_model::Stage;
struct Fake {
  uint32_t now=0,due=0;
  bool gate=true;
  std::optional<uint8_t> mask=0;
  enum class Failure {None,Timer,High,Output,Low,Schedule,Release};
  Failure fail=Failure::None;
  std::vector<std::string> log;
  void (*cb)(void*)=nullptr;void *ctx=nullptr;
  bool timer_pending=false;
  bool permit_now()const{return gate;}
  uint32_t now_ms()const{return now;}
  std::optional<uint8_t> read_mask(){return mask;}
  static std::string name(Line l){return l==Line::Power?"P":"S";}
  bool prepare_timer(void (*f)(void*),void *p){
    log.push_back("timer");cb=f;ctx=p;return fail!=Failure::Timer;
  }
  bool high(Line l){log.push_back("hi"+name(l));return fail!=Failure::High&&fail!=Failure::Release;}
  bool low(Line l){log.push_back("lo"+name(l));return fail!=Failure::Low;}
  bool output(Line l){log.push_back("out"+name(l));return fail!=Failure::Output;}
  bool input(Line l){log.push_back("in"+name(l));return true;}
  bool schedule(uint32_t ms){assert(ms==50);log.push_back("schedule");due=now+ms;timer_pending=fail!=Failure::Schedule;return timer_pending;}
  void advance(uint32_t t){now=t;if(timer_pending&&int32_t(t-due)>=0){timer_pending=false;cb(ctx);}}
  unsigned lows()const{unsigned n=0;for(auto &s:log)if(s=="loP"||s=="loS")++n;return n;}
};
using Driver=pulse_output::Driver<Fake>;
using Port=checked_motor_port::Port<Driver>;
struct Rig {
 Fake f;Driver d{f};Port p{d};
 void observe(uint8_t mask,bool permit=true){f.advance(f.now+20);f.mask=mask;p.observe(f.mask,f.now,permit);}
 void qualify(uint8_t mask,bool permit=true){for(unsigned i=0;i<3;++i)observe(mask,permit);}
 void arm(){qualify(0);assert(p.acquire());}
};
int main(){
 {
   Rig x;x.qualify(0);x.f.mask=3;assert(!x.p.acquire());assert(x.f.log.empty());
   x.f.mask=0;assert(x.p.acquire());
   assert((x.f.log==std::vector<std::string>{"timer","hiP","hiS","outP","outS"}));
   assert(x.p.submit(Intent::StartCandidate)==Delivery::Queued);
   assert(x.f.lows()==1&&!x.p.status().idle);
   assert(x.p.submit(Intent::StartCandidate)==Delivery::Uncertain&&x.f.lows()==1);
   // Independent callback releases without any Port or Adapter tick.
   x.f.advance(x.f.now+50);assert(x.p.status().idle&&x.f.log.back()=="hiP");
 }
 {
   Rig x;x.arm();x.qualify(3);
   x.f.gate=false;assert(x.p.submit(Intent::StageChangeCandidate)==Delivery::Uncertain);
   assert(x.f.lows()==0);
   x.qualify(17,false); // warning + stable RUN, no valid stage
   assert(x.p.submit(Intent::StopCandidate)==Delivery::Queued);
   assert(x.f.log[x.f.log.size()-2]=="loP");
   x.f.advance(x.f.now+50);assert(x.p.status().idle);
 }
 {
   Rig x;x.arm();x.qualify(3);x.f.mask=0;
   assert(x.p.submit(Intent::StopCandidate)==Delivery::Uncertain&&x.f.lows()==0);
   x.qualify(3);x.f.mask=5;assert(x.p.submit(Intent::StageChangeCandidate)==Delivery::Uncertain);
   x.qualify(3);x.f.advance(x.f.now+101);
   assert(x.p.submit(Intent::StopCandidate)==Delivery::Uncertain&&x.f.lows()==0);
 }
 {
   for(auto failure:{Fake::Failure::Timer,Fake::Failure::High,Fake::Failure::Output}){
     Rig x;x.qualify(0);x.f.fail=failure;
     assert(!x.p.acquire()&&!x.p.status().healthy&&x.f.lows()==0);
     assert(!x.p.acquire());
   }
   for(auto failure:{Fake::Failure::Low,Fake::Failure::Schedule}){
     Rig x;x.arm();x.f.fail=failure;
     assert(x.p.submit(Intent::StartCandidate)==Delivery::Uncertain);
     assert(!x.p.status().healthy&&!x.p.status().idle&&x.f.log.back()=="hiP");
     x.qualify(0);assert(x.p.submit(Intent::StartCandidate)==Delivery::Uncertain&&x.f.lows()==1);
   }
   Rig x;x.arm();assert(x.p.submit(Intent::StartCandidate)==Delivery::Queued);
   x.f.fail=Fake::Failure::Release;x.f.advance(x.f.now+50);
   assert(!x.p.status().healthy&&!x.p.status().idle);
   x.qualify(3);assert(x.p.submit(Intent::StopCandidate)==Delivery::Uncertain&&x.f.lows()==1);
 }
 unsigned cases=0;
 for(unsigned mask=0;mask<=63;++mask)for(bool gate:{false,true})for(auto intent:{
       Intent::StartCandidate,Intent::StageChangeCandidate,Intent::StopCandidate}){
   Rig x;x.arm();x.qualify(uint8_t(mask),gate);x.f.gate=gate;
   const bool run=bool(mask&1);
   const bool valid=mask==3||mask==5||mask==9;
   const bool expected=intent==Intent::StopCandidate?run:
     intent==Intent::StartCandidate?mask==0&&gate:valid&&gate;
   assert((x.p.submit(intent)==Delivery::Queued)==expected);
   assert(x.f.lows()==unsigned(expected));++cases;
 }
 // End-to-end adapter, distinct checked port and callback driver.
 {
   Fake f;Driver d(f);checked_motor_port::LocalController<Driver> controller(d);
   auto step=[&](uint8_t mask,std::optional<Stage> demand,bool permit=true,bool off=false){
     f.advance(f.now+20);f.mask=mask;return controller.tick(demand,permit,off);
   };
   for(int i=0;i<4;i++)step(0,Stage::One);
   assert(f.lows()==0&&controller.arm(true));
   auto r=step(0,Stage::One);
   assert(r.attempted==Intent::StartCandidate&&r.delivery==Delivery::Queued);
   r=step(0,Stage::Off,true,true);assert(r.stop_unresolved&&f.lows()==1);
   for(int i=0;i<4;i++)r=step(9,Stage::Off,true,true);
   assert(f.lows()==2&&r.stop_unresolved); // late RUN, exactly one stop
   for(int i=0;i<5;i++)r=step(0,Stage::Off,true,true);
   assert(!r.stop_unresolved&&!r.armed&&f.lows()==2);
 }
 std::cout<<cases<<" raw-mask/guard/intent dispatch combinations; ownership, immediate recheck, independent release and integrated late stop passed\n";
}
