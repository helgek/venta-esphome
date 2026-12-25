#pragma once
#include "fan_model.h"

// B58 observed GPIO stage sequence 1->2->3->1 on one supervised unit.
// This is an offline bounded target-convergence planner. No electrical
// timing, GPIO writes, safety-rated stop, or permission to operate hardware.
namespace esphome::venta_panel::stage_cycle_plan {
using fan_model::Stage;
using fan_model::Intent;
constexpr bool valid(Stage s) {return static_cast<unsigned>(s)<=3;}
constexpr bool running(Stage s) {return valid(s)&&s!=Stage::Off;}
constexpr std::optional<Stage> successor(Stage s) {
  switch(s) {
    case Stage::One:return Stage::Two;
    case Stage::Two:return Stage::Three;
    case Stage::Three:return Stage::One;
    default:return {};
  }
}
constexpr std::optional<unsigned> forward_steps(Stage from,Stage target) {
  if(!running(from)||!running(target))return {};
  return (static_cast<unsigned>(target)+3-static_cast<unsigned>(from))%3;
}
enum class State:uint8_t {Idle,Planning,AwaitFeedback,Reached,Fault};
struct Observation {
  std::optional<Stage> stage; // caller-qualified stable stage, not raw GPIO
  uint64_t generation;       // strictly increasing qualified observation
  bool permit;
};
struct Decision {State state;Intent intent;std::optional<Stage> expected;};
class Plan {
 public:
  explicit constexpr Plan(unsigned timeout_samples=10):timeout_(timeout_samples?timeout_samples:1){}
  // One bounded transaction; do not replace a pending target.
  bool begin(Stage target) {
    if((state_!=State::Idle&&state_!=State::Reached)||!valid(target))return false;
    target_=target;state_=State::Planning;started_=false;stopped_=false;
    changes_=0;waited_=0;pending_=Intent::None;expected_.reset();baseline_.reset();
    return true;
  }
  State state() const {return state_;}
  Intent pending() const {return pending_;}
  // A newer target may replace the old target only between discrete intents.
  bool retarget(Stage target) {
    if(!valid(target))return false;
    if(state_==State::Planning)state_=State::Reached;
    return begin(target);
  }
  Decision step(Observation o,bool allow_proposal=true) {
    if(state_==State::Idle||state_==State::Reached||state_==State::Fault)return result();
    if(!o.permit||!o.stage||!valid(*o.stage))return fail();
    if(last_generation_&&o.generation<*last_generation_)return fail();
    if(last_generation_&&o.generation==*last_generation_)
      return o.stage==last_stage_?result():fail();
    last_generation_=o.generation;last_stage_=o.stage;
    Stage now=*o.stage;
    if(state_==State::AwaitFeedback) {
      // Start accepts any valid actual running stage. A discrete stage
      // request, in contrast, must match the observed cycle successor.
      bool arrived=pending_==Intent::StartCandidate?running(now):now==expected_;
      if(arrived) {
        baseline_=now;pending_=Intent::None;expected_.reset();
        state_=now==target_?State::Reached:State::Planning;
      } else if(now!=baseline_||++waited_>=timeout_)return fail();
      return result(); // never chain on the feedback-completion sample
    }
    if(baseline_&&now!=baseline_)return fail(); // unsolicited stage/run change
    if(now==target_){state_=State::Reached;return result();}
    baseline_=now;
    if(!allow_proposal)return result();
    waited_=0;
    if(now==Stage::Off) {
      if(started_||target_==Stage::Off)return fail();
      started_=true;pending_=Intent::StartCandidate;expected_.reset();
    } else if(target_==Stage::Off) {
      if(stopped_)return fail();
      stopped_=true;pending_=Intent::StopCandidate;expected_=Stage::Off;
    } else {
      if(changes_>=2)return fail();
      ++changes_;pending_=Intent::StageChangeCandidate;expected_=successor(now);
    }
    state_=State::AwaitFeedback;
    return {state_,pending_,expected_};
  }
  // An external protection/stop controller must handle physical stop
  // on fault or cancellation; this planner never guesses a toggle.
  void cancel(){if(state_==State::Planning||state_==State::AwaitFeedback)fail();}
  bool reset_at_off(Observation o) {
    if(state_!=State::Fault||!o.permit||o.stage!=Stage::Off||
       (last_generation_&&o.generation<=*last_generation_))return false;
    last_generation_=o.generation;last_stage_=o.stage;state_=State::Idle;pending_=Intent::None;
    expected_.reset();baseline_.reset();return true;
  }
 private:
  Decision result()const{return {state_,Intent::None,expected_};}
  Decision fail(){state_=State::Fault;pending_=Intent::None;expected_.reset();return result();}
  State state_=State::Idle;
  Stage target_=Stage::Off;
  Intent pending_=Intent::None;
  std::optional<Stage> expected_,baseline_,last_stage_;
  std::optional<uint64_t> last_generation_;
  unsigned timeout_,waited_=0,changes_=0;
  bool started_=false,stopped_=false;
};
}
