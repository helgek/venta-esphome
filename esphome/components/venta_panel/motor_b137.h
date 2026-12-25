#pragma once
#include "checked_motor_port.h"
#include <array>
#include <mutex>
#include <string>

// B137 fan control, host-testable. Runs in its own task and is the only user of the two
// request lines. The main loop only publishes a wish, a permit and a sign of life.
// Evidence rule, same as the original firmware: missing water can only be detected while
// the fan turns, so a start needs quiet inputs and the running check stops it again.
namespace venta_b137 {
using namespace esphome::venta_panel;
using fan_model::Stage;
enum class Phase:uint8_t {Idle,Active,Stopping,Fault};
enum class Problem:uint8_t {None,Water,Housing,Motor,Driver};
struct Status {uint8_t mask=255;Phase phase=Phase::Idle;Problem problem=Problem::None;bool clean=false;uint8_t acknowledged=0;bool refilled=false;};
// Every change of the inputs or of the control, for evaluating real tests.
struct Event {uint32_t ms;uint8_t mask,phase,problem,pulses;};
// Written by the main loop, read by the fan task, and the other way round for the status.
struct Shared {
  std::atomic<uint32_t> beat{0},status{255};
  std::atomic<uint8_t> want{0},acknowledge{0};
  std::atomic<bool> permit{false},testing{false}; // testing: short run to look for water
  void put(const Status &s){status.store(uint32_t(s.mask)|uint32_t(s.phase)<<8|uint32_t(s.problem)<<12|uint32_t(s.clean)<<16|uint32_t(s.refilled)<<17|uint32_t(s.acknowledged)<<24);}
  Status get()const{const auto v=status.load();return {uint8_t(v),Phase(v>>8&15),Problem(v>>12&15),bool(v>>16&1),uint8_t(v>>24),bool(v>>17&1)};}
  mutable std::mutex m;std::array<Event,64> log{};uint32_t logged=0;
  void add(const Event &e){if(!m.try_lock())return;const auto &l=log[(logged+63)%64];if(!logged||l.mask!=e.mask||l.phase!=e.phase||l.problem!=e.problem||l.pulses!=e.pulses)log[logged++%64]=e;m.unlock();}
  std::string text()const{
    std::lock_guard<std::mutex> l(m);std::string o="FAN,ms:mask:phase:problem:pulses";
    for(uint32_t i=logged>64?logged-64:0;i<logged;++i){const auto &e=log[i%64];o+=";"+std::to_string(e.ms)+":"+std::to_string(e.mask)+":"+std::to_string(e.phase)+":"+std::to_string(e.problem)+":"+std::to_string(e.pulses);}
    return o;
  }
};
// Water and housing count only after a continuous low level (original: more than 500 ms;
// splashing makes the water input flicker for minutes). Fan feedback is never filtered here.
template<class Hw> class Filtered {
 public:
  static constexpr uint32_t water_ms=500,housing_ms=200;
  explicit Filtered(Hw &h):h_(h){}
  void sample(uint32_t now){
    raw_=matched();
    if(!raw_)return;
    held_=uint8_t(held(16,water_ms,water_,now)|held(32,housing_ms,housing_,now));
  }
  std::optional<uint8_t> raw()const{return raw_;}
  uint8_t warnings()const{return held_;}
  void permit(bool p){permit_=p;}
  std::optional<uint8_t> read_mask(){auto r=matched();if(r)r=uint8_t((*r&15)|held_);return r;}
  uint32_t now_ms()const{return h_.now_ms();}
  bool permit_now()const{return permit_;}
  bool prepare_timer(void(*f)(void*),void*a){return h_.prepare_timer(f,a);}
  bool high(pulse_output::Line l){return h_.high(l);}
  bool low(pulse_output::Line l){++pulses_;return h_.low(l);}
  uint8_t pulses()const{return pulses_;}
  bool output(pulse_output::Line l){return h_.output(l);}
  bool input(pulse_output::Line l){return h_.input(l);}
  bool schedule(uint32_t ms){return h_.schedule(ms);}
 private:
  // One edge between two reads is not a broken line; three mismatches in a row are.
  std::optional<uint8_t> matched(){for(int i=0;i<3;++i){auto r=h_.read_mask();if(r&&*r<=63)return r;}return std::nullopt;}
  uint8_t held(uint8_t bit,uint32_t ms,std::optional<uint32_t> &since,uint32_t now){
    if(!(*raw_&bit)){since.reset();return 0;}
    if(!since)since=now;
    return uint32_t(now-*since)>=ms?bit:0;
  }
  Hw &h_;
  std::optional<uint8_t> raw_;
  std::optional<uint32_t> water_,housing_;
  uint8_t held_=0,pulses_=0;
  bool permit_=false;
};
template<class Hw> class Controller {
 public:
  static constexpr uint32_t clean_ms=600,pause_ms=3000,hold_ms=60,beat_ms=3000,dirty_ms=1500,stray_ms=1000,odd_ms=3000,dry_memory_ms=8000,settle_ms=5000;
  Controller(Hw &h,Shared &s):in_(h),driver_(in_),s_(s){local_.emplace(driver_);}
  Controller(const Controller&)=delete;
  Controller&operator=(const Controller&)=delete;
  // Every 20 ms. A stalled main loop or a lost permit ends in a normal stop.
  void tick(){
    const auto now=in_.now_ms();
    in_.sample(now);
    const bool live=s_.permit.load()&&uint32_t(now-s_.beat.load())<=beat_ms;
    in_.permit(live);
    const unsigned want=live&&s_.want.load()<=3?s_.want.load():0;
    const auto raw=in_.raw();
    since(raw==uint8_t(0),clean_,now);
    const bool clean=lasted(clean_,clean_ms,now);
    since(raw&&(*raw&1)&&!armed_&&!stopping_,stray_,now);
    since(raw&&(*raw&16)&&!(*raw&1)&&want&&!armed_&&!stopping_,dry_,now);
    since(want&&raw!=uint8_t(0)&&!armed_&&!stopping_,odd_,now);
    if(raw&&(*raw&16))dry_at_=now;
    if(problem_==Problem::Water&&(in_.warnings()&32))opened_=true;
    if(opened_&&clean)refilled_=true; // closed again while waiting for water
    // The fan board may resume by itself after a refill. One stop pulse, then a normal start.
    if(lasted(stray_,stray_ms,now)&&problem_==Problem::Water&&driver_.status().owned&&driver_.status().idle&&!strayed_){strayed_=refilled_=true;driver_.pulse(pulse_output::Line::Power);stray_.reset();}
    if(!(raw&&(*raw&1)))strayed_=false;
    if(lasted(stray_,stray_ms,now)||lasted(odd_,odd_ms,now)){if(problem_==Problem::Water)problem_=Problem::None;set(Problem::Motor);}
    if(lasted(dry_,dirty_ms,now))set(Problem::Water);
    if(in_.warnings()&32)set(Problem::Housing);
    answer(clean,live,want,now);
    const bool off=armed_&&(!want||problem_!=Problem::None);
    if(armed_&&!off)advance(want,now);
    const auto r=local_->tick(armed_&&!off?std::optional<Stage>(goal_):std::nullopt,live,off);
    const bool was=armed_||stopping_;
    armed_=r.armed;stopping_=r.stopping;fault_=r.fault!=motor_adapter::Fault::None;
    if(r.feedback.stage!=seen_){seen_=r.feedback.stage;seen_at_=now;}
    if(was&&!armed_&&!stopping_)stopped_=now;
    guard_=r.fault==motor_adapter::Fault::Guard;
    // The fan board stops the motor by itself without water, often before the input is low for 0.5 s.
    // Recorded 2026-12-23: without water the board drops the stage and stays switched on with the
    // water line low. It keeps that state, even after water returns, until it is switched off and on.
    const bool self=raw&&(!(*raw&15)||(*raw&15)==1)&&((s_.testing.load()&&!(*raw&15))||(dry_at_&&uint32_t(now-*dry_at_)<=dry_memory_ms));
    if(fault_&&!guard_)set(r.fault==motor_adapter::Fault::Warning?(in_.warnings()&32?Problem::Housing:Problem::Water):
      r.fault==motor_adapter::Fault::Transport?Problem::Driver:self?Problem::Water:Problem::Motor);
    // When the upper part is lifted, the stage can change just before the water input does.
    since(problem_==Problem::Motor,motor_,now);
    if(motor_&&uint32_t(now-*motor_)<=1000&&raw&&!(*raw&15)&&dry_at_&&uint32_t(now-*dry_at_)<=dry_memory_ms&&driver_.status().healthy)problem_=Problem::Water;
    // A start request without any answer leaves the old session open. Once the fan has clearly
    // stood still, close it, so that a later request can start fresh.
    since(stopping_&&fault_&&raw&&!(*raw&15),settled_,now);
    if(lasted(settled_,settle_ms,now)&&driver_.status().healthy){local_.emplace(driver_);stopping_=armed_=fault_=guard_=false;settled_.reset();stopped_=now;}
    if(!armed_&&!stopping_&&!fault_&&problem_==Problem::None&&want&&clean&&
       (!stopped_||uint32_t(now-*stopped_)>=pause_ms)){
      armed_=local_->arm(true);
      if(armed_)goal_=Stage::One;
      else if(!driver_.status().healthy)set(Problem::Driver);
    }
    // The stop is immediate; only the message waits until the cause is certain.
    const bool unsure=problem_==Problem::Motor&&motor_&&uint32_t(now-*motor_)<500;
    const Status st{raw?*raw:uint8_t(255),stopping_||unsure?Phase::Stopping:problem_!=Problem::None?Phase::Fault:armed_?Phase::Active:Phase::Idle,
      unsure?Problem::None:problem_,clean&&!stopping_&&!unsure,answered_,refilled_};
    s_.put(st);s_.add({now,st.mask,uint8_t(st.phase),uint8_t(st.problem),in_.pulses()});
  }
 private:
  static void since(bool on,std::optional<uint32_t> &t,uint32_t now){if(!on)t.reset();else if(!t)t=now;}
  static bool lasted(const std::optional<uint32_t> &t,uint32_t ms,uint32_t now){return t&&uint32_t(now-*t)>=ms;}
  // The first cause stays; the driver problem is final until a restart.
  void set(Problem p){if(problem_==Problem::None||p==Problem::Driver)problem_=p;}
  void answer(bool clean,bool live,unsigned want,uint32_t now){
    const uint8_t a=s_.acknowledge.load();
    const bool asked=a!=answered_;
    const bool still=clean&&!armed_&&!stopping_;
    // A closed housing clears its message by itself; the fan stays off until a new request.
    const bool closed=problem_==Problem::Housing&&!want&&lasted(clean_,1000,now);
    if(still&&problem_!=Problem::Driver&&(asked||closed||(guard_&&problem_==Problem::None))){
      in_.permit(true); // clearing the message never moves a line; starting checks the real permit again
      if(!fault_||local_->acknowledge(true)){problem_=Problem::None;fault_=guard_=opened_=refilled_=false;dry_at_.reset();}
      in_.permit(live);
    }
    if(asked)answered_=a;
  }
  // One step at a time, the next request follows as soon as the feedback is confirmed (original: about every 0.1 s)
  void advance(unsigned want,uint32_t now){
    if(seen_==goal_&&Stage(want)!=goal_&&uint32_t(now-seen_at_)>=hold_ms)goal_=*stage_cycle_plan::successor(goal_);
  }
  Filtered<Hw> in_;
  pulse_output::Driver<Filtered<Hw>> driver_;
  std::optional<checked_motor_port::LocalController<pulse_output::Driver<Filtered<Hw>>>> local_;
  Shared &s_;
  Problem problem_=Problem::None;
  Stage goal_=Stage::One;
  std::optional<Stage> seen_;
  std::optional<uint32_t> clean_,stray_,dry_,odd_,stopped_,settled_,dry_at_,motor_;
  uint32_t seen_at_=0;
  uint8_t answered_=0;
  bool armed_=false,stopping_=false,fault_=false,guard_=false,opened_=false,refilled_=false,strayed_=false;
};
}
