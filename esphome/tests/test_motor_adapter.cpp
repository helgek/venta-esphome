#include "../components/venta_panel/motor_adapter.h"
#include <cassert>
#include <iostream>
#include <vector>
#include <algorithm>
using namespace esphome::venta_panel;
using namespace motor_adapter;
struct MockPort {
  PortState state{true,true,true};
  uint32_t now=0,due=0;
  Stage actual=Stage::Off,start=Stage::One;
  std::optional<Intent> pending;
  std::vector<Intent> sent;
  unsigned delay_ms=240; // simulated, not hardware measurement
  bool respond=true,uncertain=false;
  PortState status()const{return state;}
  Delivery submit(Intent i) {
    assert(state.owned&&state.idle&&state.healthy&&i!=Intent::None);
    sent.push_back(i);state.idle=false;pending=i;due=now+delay_ms;
    return uncertain?Delivery::Uncertain:Delivery::Queued;
  }
  void advance(uint32_t t){
    now=t;
    if(pending&&int32_t(t-due)>=0) {
      if(respond){
        if(*pending==Intent::StartCandidate)actual=start;
        else if(*pending==Intent::StopCandidate)actual=Stage::Off;
        else actual=*stage_cycle_plan::successor(actual);
      }
      pending.reset();state.idle=true;
    }
  }
  uint8_t mask()const{
    switch(actual){case Stage::Off:return 0;case Stage::One:return 3;case Stage::Two:return 5;default:return 9;}
  }
  unsigned count(Intent i)const{return std::count(sent.begin(),sent.end(),i);}
};
struct Rig {
  MockPort port;
  Adapter<MockPort> adapter{port};
  uint32_t t=0;
  Report step(std::optional<Stage> d=std::nullopt,bool permit=true,bool off=false,
              std::optional<uint8_t> override_mask=std::nullopt) {
    t+=20;port.advance(t);
    return adapter.tick(override_mask?override_mask:std::optional<uint8_t>{port.mask()},t,d,permit,off);
  }
  void arm(){for(int i=0;i<4;i++)step();assert(adapter.arm(t,true));}
  Report go(std::optional<Stage>d,unsigned ticks=100,bool permit=true,bool off=false) {
    Report r{};for(unsigned i=0;i<ticks;i++)r=step(d,permit,off);return r;
  }
};
int main(){
 unsigned cases=0;
 for(unsigned startup=1;startup<=3;++startup)for(unsigned target=1;target<=3;++target){
   Rig x;x.port.start=Stage(startup);
   x.go(Stage(target),8);assert(x.port.sent.empty()); // demand is not arm
   assert(x.adapter.arm(x.t,true));
   auto r=x.go(Stage(target));
   assert(r.fault==Fault::None&&r.feedback.stage==Stage(target));
   assert(x.port.count(Intent::StartCandidate)==1);
   assert(x.port.count(Intent::StageChangeCandidate)==*stage_cycle_plan::forward_steps(Stage(startup),Stage(target)));
   r=x.go(Stage::Off,60);
   assert(!r.stop_unresolved&&r.feedback.stage==Stage::Off&&r.armed);
   assert(x.port.count(Intent::StopCandidate)==1);
   r=x.go(Stage(target));assert(r.feedback.stage==Stage(target)&&r.fault==Fault::None);
   r=x.go(Stage::Off,60,true,true);assert(!r.armed&&!r.stop_unresolved);
   unsigned count=x.port.sent.size();x.go(Stage::Three);assert(x.port.sent.size()==count);
   assert(x.adapter.arm(x.t,true)); // explicit arm, no retained action
   ++cases;
 }
 {
   Rig x;x.port.start=Stage::Three;x.arm();
   x.step(Stage::Three);assert(x.port.count(Intent::StartCandidate)==1);
   // OFF arrives while start is still in flight, before RUN feedback.
   auto r=x.step(Stage::Off,true,true);assert(r.stop_unresolved&&x.port.count(Intent::StopCandidate)==0);
   r=x.go(Stage::Three,60);assert(!r.armed&&r.feedback.stage==Stage::Off&&x.port.count(Intent::StopCandidate)==1);
   assert(x.port.count(Intent::StageChangeCandidate)==0);
 }
 {
   Rig x;x.arm();x.port.respond=false;
   auto r=x.go(Stage::One,270);
   assert(r.fault==Fault::Deadline&&r.stop_unresolved&&r.feedback.stage==Stage::Off);
   assert(!x.adapter.acknowledge(x.t,true));
   x.port.actual=Stage::One;x.port.respond=true;
   r=x.go(Stage::Three,80);assert(r.fault==Fault::Deadline&&!r.stop_unresolved&&r.feedback.stage==Stage::Off);
   assert(x.port.count(Intent::StartCandidate)==1&&x.port.count(Intent::StopCandidate)==1);
   assert(x.adapter.acknowledge(x.t,true));x.go(Stage::Three);assert(x.port.count(Intent::StartCandidate)==1);
 }
 {
   Rig x;x.arm();x.go(Stage::One);
   x.port.respond=false;x.port.uncertain=true;
   auto r=x.go(Stage::Off,300);
   assert(r.fault==Fault::Transport&&r.stop_unresolved);
   assert(x.port.count(Intent::StopCandidate)==1);
   assert(!x.adapter.acknowledge(x.t,true));
 }
 {
   Rig x;x.arm();x.go(Stage::One);
   x.port.state.owned=false;
   auto r=x.step(Stage::Three);assert(r.fault==Fault::Transport&&r.stop_unresolved);
   assert(x.port.count(Intent::StopCandidate)==0);
   x.port.state.owned=true;
   r=x.go(Stage::Three,60,false);assert(r.feedback.stage==Stage::Off&&x.port.count(Intent::StopCandidate)==1);
 }
 {
   Rig x;x.arm();x.go(Stage::One);
   // RUN remains qualified while stage bits become ambiguous and warning
   // is seen. Stop must not wait for a valid stage.
   auto r=x.step(Stage::Three,true,false,17);
   assert(r.fault==Fault::Warning&&r.attempted==Intent::StopCandidate);
   assert(x.port.count(Intent::StageChangeCandidate)==0);
   r=x.go(Stage::Three,60);assert(r.feedback.stage==Stage::Off&&!r.stop_unresolved);
 }
 {
   Rig x;x.arm();x.go(Stage::One);
   x.t+=200;auto r=x.step(Stage::Three);
   assert(r.fault==Fault::Feedback&&r.stop_unresolved);
   r=x.go(Stage::Three,60);assert(r.feedback.stage==Stage::Off&&x.port.count(Intent::StopCandidate)==1);
 }
 {
   Rig x;x.arm();x.go(Stage::One);
   x.step(Stage::Three); // stage next pending
   assert(x.port.count(Intent::StageChangeCandidate)==1);
   x.step(Stage::One); // retarget before confirmation
   auto r=x.go(Stage::One);
   assert(r.fault==Fault::None&&r.feedback.stage==Stage::One);
   assert(x.port.count(Intent::StageChangeCandidate)==3); // 1->2 then 2->3->1
 }
 {
   Rig x;x.arm();x.port.uncertain=true;x.port.respond=true;
   auto r=x.step(Stage::Three);
   assert(r.fault==Fault::Transport&&r.stop_unresolved&&x.port.count(Intent::StartCandidate)==1);
   x.port.uncertain=false;
   r=x.go(Stage::Three,80);
   assert(r.feedback.stage==Stage::Off&&!r.stop_unresolved&&x.port.count(Intent::StopCandidate)==1);
   assert(x.port.count(Intent::StageChangeCandidate)==0);
 }
 {
   Rig x;x.arm();x.go(Stage::One);
   x.port.delay_ms=1000;
   auto r=x.step(Stage::Off,true,true);
   assert(r.attempted==Intent::StopCandidate&&r.stop_unresolved);
   // Even qualified reported OFF cannot erase an outstanding output
   // obligation until the mock transport reports idle and healthy.
   x.port.actual=Stage::Off;
   r=x.go(Stage::Off,10,true,true);
   assert(r.feedback.stage==Stage::Off&&r.stop_unresolved&&x.port.count(Intent::StopCandidate)==1);
   r=x.go(Stage::Off,80,true,true);
   assert(!r.stop_unresolved&&!r.armed);
 }
 {
   Rig x;x.t=0xffffff00u;x.arm();x.port.start=Stage::Three;
   auto r=x.go(Stage::One);
   assert(r.fault==Fault::None&&r.feedback.stage==Stage::One);
 }
 {
   Rig x;x.arm();x.go(Stage::One);
   x.port.respond=false;x.step(Stage::Two);
   x.port.actual=Stage::Three; // wrong expected successor
   auto r=x.go(Stage::Two,30);
   assert(r.fault==Fault::Unexpected&&x.port.count(Intent::StageChangeCandidate)==1);
   assert(x.port.count(Intent::StopCandidate)==1&&r.stop_unresolved);
 }
 {
   Rig x;x.arm();x.go(Stage::One);
   x.port.delay_ms=400;x.step(Stage::Three);
   // During the outstanding step, unmatched stage pattern may settle;
   // never issue another stage command using this partial RUN sample.
   for(unsigned i=0;i<6;++i) {
     auto r=x.step(Stage::Three,true,false,1);
     assert(r.fault==Fault::None&&r.attempted==Intent::None);
   }
   auto r=x.go(Stage::Three);
   assert(r.feedback.stage==Stage::Three&&x.port.count(Intent::StageChangeCandidate)==2);
 }
 {
   Rig x;x.arm();x.port.respond=false;x.step(Stage::Three);
   x.step(Stage::Off); // automatic off, not explicit disarm
   // Keep unknown start pending until past the stop deadline.
   auto r=x.go(Stage::Three,260);
   assert(r.fault!=Fault::None&&r.stop_unresolved);
   x.port.actual=Stage::Two;x.port.respond=true;r=x.go(Stage::Three,80);
   assert(r.feedback.stage==Stage::Off&&!r.armed&&r.fault!=Fault::None);
   assert(x.port.count(Intent::StartCandidate)==1&&x.port.count(Intent::StopCandidate)==1);
 }
 // Every raw mask, independently of the guard, during a pending step.
 unsigned raw_cases=0;
 for(unsigned mask=0;mask<=63;++mask)for(bool permit:{false,true}){
   Rig x;x.arm();x.go(Stage::One);x.step(Stage::Two);
   auto r=x.step(Stage::Two,permit,false,uint8_t(mask));
   assert(r.attempted!=Intent::StageChangeCandidate&&r.attempted!=Intent::StartCandidate);
   if(!permit||(mask&0x30))assert(r.fault!=Fault::None&&r.stop_unresolved);
   assert(x.port.count(Intent::StageChangeCandidate)==1);++raw_cases;
 }
 assert(raw_cases==128);
 std::cout<<cases<<" mock startup/target and auto restart cases; stop pending, delay, uncertainty, warning, ownership, scheduler and retarget passed\n";
}
