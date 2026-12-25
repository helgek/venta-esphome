#pragma once
#include "motor_feedback_qualification.h"

// Offline output-arbitration model, no physical outputs. A STOP intention
// is a one-shot proposal for a separately reviewed transport, NOT a claim
// of actuation or qualified safety. A stable RUN can be known even when
// the stage is not known. No normal-operating permit gates an urgent stop;
// line ownership and healthy/idle transport are independent prerequisites.
namespace esphome::venta_panel::stop_intent_arbiter {
using motor_feedback_qualification::Reading;
enum class State:uint8_t {Idle,Latched,AwaitOff,OffObserved,Unresolved};
struct Result {State state;bool proposal;bool unresolved;};
class Arbiter {
 public:
  static constexpr uint32_t deadline_ms=5000;
  bool request(bool pending_start,uint32_t now) {
    if(state_!=State::Idle)return false;
    state_=State::Latched;requested_=now;uncertain_start_=pending_start;
    return true;
  }
  Result step(const Reading &f,uint32_t now,bool transport_owned,bool transport_idle,bool transport_healthy) {
    if(state_==State::Idle||state_==State::OffObserved)return result();
    // Timeout is sticky until independently observed OFF, but does not
    // forbid a first late stop proposal if a late RUN becomes qualified.
    if(uint32_t(now-requested_)>=deadline_ms)state_=State::Unresolved;
    if(f.run==true)uncertain_start_=false;
    if(f.fresh&&f.stage==fan_model::Stage::Off&&f.run==false&&!uncertain_start_&&
       (!sent_||f.generation>sent_generation_)) {
      state_=State::OffObserved;return result();
    }
    if(!sent_&&f.run==true&&transport_owned&&transport_idle&&transport_healthy) {
      sent_=true;sent_generation_=f.generation;requested_=now;
      state_=State::AwaitOff;return {state_,true,true};
    }
    return result();
  }
  // The consumer must call this on rejected or uncertain delivery.
  // Never "un-send" a power-toggle intent or retry on timeout.
  void delivery_uncertain(){if(sent_&&state_!=State::OffObserved)state_=State::Unresolved;}
  bool reset_after_off(const Reading &f) {
    if(state_!=State::OffObserved||!f.fresh||f.run!=false||f.stage!=fan_model::Stage::Off)return false;
    state_=State::Idle;sent_=false;uncertain_start_=false;return true;
  }
 private:
  Result result()const{return {state_,false,state_!=State::Idle&&state_!=State::OffObserved};}
  State state_=State::Idle;
  uint32_t requested_=0;
  uint64_t sent_generation_=0;
  bool sent_=false,uncertain_start_=false;
};
}
