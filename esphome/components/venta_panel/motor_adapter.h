#pragma once
#include "stage_cycle_plan.h"
#include "motor_feedback_qualification.h"
#include "stop_intent_arbiter.h"
#include <limits>

// B62 common adapter boundary. This template intentionally has no ESP32
// GPIO, timer or API calls. Only the mock transport is instantiated in
// tests. A physical port would need its own reviewed ownership and release
// checks and must recheck the requested operation at actual dispatch.
namespace esphome::venta_panel::motor_adapter {
using fan_model::Stage;
using fan_model::Intent;
using Q=motor_feedback_qualification::Qualifier;
using Reading=motor_feedback_qualification::Reading;
using P=stage_cycle_plan::State;
using S=stop_intent_arbiter::State;
enum class Fault:uint8_t {None,Warning,Guard,Feedback,Unexpected,Deadline,Transport};
enum class Delivery:uint8_t {Queued,Uncertain};
struct PortState {bool owned,idle,healthy;};
struct Report {
  Reading feedback;
  Fault fault;
  bool armed,stopping,stop_unresolved;
  Intent attempted;
  std::optional<Delivery> delivery;
};
template<class Port> class Adapter {
 public:
  static constexpr uint32_t feedback_deadline_ms=5000;
  explicit Adapter(Port &port):port_(port){}
  // Separate explicit software session authorization; never from a saved
  // preference or an automatic recommendation. No transport call here.
  bool arm(uint32_t now,bool permit) {
    auto f=qualifier_.view(now);auto p=port_.status();
    if(armed_||stopping_||fault_!=Fault::None||!permit||f.warning_seen||
       !full_off(f)||!ready(p))return false;
    armed_=true;monitor_=true;last_valid_=now;last_tick_=now;last_stage_=Stage::Off;
    plan_=new_plan();target_.reset();last_consumed_=f.generation;
    return true;
  }
  Report tick(std::optional<uint8_t> matched_mask,uint32_t now,
              std::optional<Stage> demand,bool permit,bool explicit_off=false) {
    auto f=qualifier_.observe(matched_mask,now);auto p=port_.status();
    Intent attempted=Intent::None;std::optional<Delivery> delivery;
    if(!monitor_)return report(f,attempted,delivery);
    if(fault_!=Fault::None&&fault_stop_done_)
      return report(f,attempted,delivery);
    if(!armed_&&!stopping_) {
      // A new RUN after a completed explicit disarm is a separate
      // unresolved condition, not permission for another toggle.
      if(f.run==true){fault_=Fault::Unexpected;fault_stop_done_=true;}
      return report(f,attempted,delivery);
    }
    if(f.warning_seen)latch(Fault::Warning,now);
    if(!permit)latch(Fault::Guard,now);
    if(!p.owned||!p.healthy)latch(Fault::Transport,now);
    if(!matched_mask||*matched_mask>63)latch(Fault::Feedback,now);
    if(demand&&!stage_cycle_plan::valid(*demand))latch(Fault::Unexpected,now);
    // No motion request after a discontinuity in qualified sampling,
    // including scheduler gaps. Pending stage patterns may settle while
    // raw matching samples remain available; wall clock bounds the wait.
    if(last_tick_&&uint32_t(now-*last_tick_)>Q::maximum_gap_ms)latch(Fault::Feedback,now);
    last_tick_=now;
    if(plan_.state()==P::AwaitFeedback&&uint32_t(now-pending_since_)>=feedback_deadline_ms)
      latch(Fault::Deadline,now);
    if(stopping_&&uint32_t(now-stop_started_)>=feedback_deadline_ms)latch(Fault::Deadline,now);
    if(explicit_off){disable_after_stop_=true;request_stop(now);}
    else if(demand==Stage::Off)request_stop(now);
    if(!stopping_&&f.fresh&&f.stage&&p.idle) {
      // Only a new qualified full stage may complete or propose a command.
      if(f.generation>last_consumed_) {
        last_consumed_=f.generation;last_valid_=now;
        if(last_stage_&&f.stage!=last_stage_&&plan_.state()!=P::AwaitFeedback)
          latch(Fault::Unexpected,now);
        last_stage_=f.stage;
        if(!stopping_) {
          if(demand&&stage_cycle_plan::running(*demand)&&demand!=target_&&plan_.state()!=P::AwaitFeedback) {
            if(!plan_.retarget(*demand))latch(Fault::Unexpected,now);
            else target_=demand;
          }
          if(!stopping_&&target_) {
            const bool start_permitted=armed_&&permit&&ready(p)&&demand==target_;
            const bool pending_start=plan_.pending()==Intent::StartCandidate;
            auto d=plan_.step({f.stage,f.generation,true},start_permitted);
            if(d.state==P::Fault)latch(Fault::Unexpected,now,pending_start);
            else if(d.intent!=Intent::None) {
              // No command is retried when delivery is uncertain. Only
              // the stop arbiter can ever generate StopCandidate.
              if(d.intent==Intent::StopCandidate)latch(Fault::Unexpected,now);
              else {
                attempted=d.intent;pending_since_=now;
                delivery=port_.submit(attempted);
                if(*delivery!=Delivery::Queued)latch(Fault::Transport,now);
              }
            }
          }
        }
      }
    } else if(!stopping_&&plan_.state()!=P::AwaitFeedback&&
              ((!f.stage&&f.fresh)||uint32_t(now-last_valid_)>Q::maximum_gap_ms)) {
      latch(Fault::Feedback,now);
    }
    if(stopping_&&attempted==Intent::None) {
      // Do not conclude OFF until transport ownership/release are known.
      // Stable RUN remains separately visible while the full mask settles.
      auto qualified=f;
      if(!ready(p))qualified.fresh=false;
      auto r=stop_.step(qualified,now,p.owned,p.idle,p.healthy);
      if(r.proposal) {
        attempted=Intent::StopCandidate;delivery=port_.submit(attempted);
        if(*delivery!=Delivery::Queued) {
          stop_.delivery_uncertain();if(fault_==Fault::None)fault_=Fault::Transport;
          disable_after_stop_=true;
        }
      } else if(r.state==S::OffObserved&&ready(p)&&full_off(f)) {
        // Reset only after the arbiter confirms a qualified OFF. Even
        // automatic restart gets a separate later sampling tick.
        (void)stop_.reset_after_off(f);
        stopping_=false;plan_=new_plan();target_.reset();
        last_stage_=Stage::Off;last_valid_=now;last_consumed_=f.generation;
        if(disable_after_stop_||fault_!=Fault::None)armed_=false;
        if(fault_!=Fault::None)fault_stop_done_=true;
        disable_after_stop_=false;
      } else if(r.state==S::Unresolved) {
        if(fault_==Fault::None)fault_=Fault::Deadline;
        disable_after_stop_=true;
      }
    }
    return report(f,attempted,delivery);
  }
  bool acknowledge(uint32_t now,bool permit) {
    auto f=qualifier_.view(now);auto p=port_.status();
    if(fault_==Fault::None||stopping_||!fault_stop_done_||!permit||
       f.warning_seen||!full_off(f)||!ready(p))return false;
    fault_=Fault::None;fault_stop_done_=false;armed_=false;monitor_=false;
    last_tick_.reset();target_.reset();plan_=new_plan();return true;
  }
 private:
  static stage_cycle_plan::Plan new_plan(){
    // B59 sample counter was a virtual policy, not target timing.
    // Adapter uses an independent monotonic wall-clock deadline.
    return stage_cycle_plan::Plan(std::numeric_limits<unsigned>::max());
  }
  static bool ready(PortState p){return p.owned&&p.idle&&p.healthy;}
  static bool full_off(const Reading &f){return f.fresh&&f.stage==Stage::Off&&f.run==false;}
  void request_stop(uint32_t now,bool uncertain=false) {
    if(stopping_)return;
    const bool pending_start=uncertain||plan_.pending()==Intent::StartCandidate;
    (void)stop_.request(pending_start,now);
    plan_.cancel();stopping_=true;stop_started_=now;
  }
  void latch(Fault f,uint32_t now,bool uncertain=false) {
    if(fault_==Fault::None)fault_=f;
    disable_after_stop_=true;request_stop(now,uncertain);
  }
  Report report(const Reading &f,Intent i,std::optional<Delivery> d)const {
    return {f,fault_,armed_,stopping_,stopping_||(fault_!=Fault::None&&!full_off(f)),i,d};
  }
  Port &port_;
  Q qualifier_;
  stage_cycle_plan::Plan plan_=new_plan();
  stop_intent_arbiter::Arbiter stop_;
  Fault fault_=Fault::None;
  std::optional<Stage> target_,last_stage_;
  std::optional<uint32_t> last_tick_;
  uint32_t last_valid_=0,pending_since_=0,stop_started_=0;
  uint64_t last_consumed_=0;
  bool armed_=false,monitor_=false,stopping_=false,disable_after_stop_=false,fault_stop_done_=false;
};
}
