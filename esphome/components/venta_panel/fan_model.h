#pragma once
#include <cstdint>
#include <optional>

// Pure software model; intentionally no GPIO mappings for output writes,
// no timing of electrical pulses and no motor, relay or safety interlock IO.
namespace esphome::venta_panel::fan_model {
enum class Stage : uint8_t { Off, One, Two, Three };
enum class FeedbackKind : uint8_t { Off, Running, MissingStage, Contradictory };
struct Sample {
  bool run_low, stage1_low, stage2_low, stage3_low;
  bool warning13_low, warning35_low;
  bool fresh;  // caller must establish freshness
};
struct Feedback {
  FeedbackKind kind;
  std::optional<Stage> stage;
};
constexpr Feedback decode(const Sample &s) {
  const unsigned count=unsigned(s.stage1_low)+unsigned(s.stage2_low)+unsigned(s.stage3_low);
  if (!s.run_low)
    return count==0?Feedback{FeedbackKind::Off,Stage::Off}:Feedback{FeedbackKind::Contradictory,std::nullopt};
  if (count==0) return {FeedbackKind::MissingStage,std::nullopt};
  if (count!=1) return {FeedbackKind::Contradictory,std::nullopt};
  return {FeedbackKind::Running,s.stage1_low?Stage::One:s.stage2_low?Stage::Two:Stage::Three};
}
enum class Fault:uint8_t { None, Stale, Warning35, Warning13, MissingStage, Contradictory, FeedbackTimeout, UnexpectedRunTransition };
constexpr Fault fault(const Sample &s) {
  if (!s.fresh) return Fault::Stale;
  if (s.warning35_low) return Fault::Warning35;
  if (s.warning13_low) return Fault::Warning13;
  const auto f=decode(s);
  if (f.kind==FeedbackKind::MissingStage) return Fault::MissingStage;
  if (f.kind==FeedbackKind::Contradictory) return Fault::Contradictory;
  return Fault::None;
}
enum class Intent:uint8_t { None, StartCandidate, StopCandidate, StageChangeCandidate };
enum class State:uint8_t { Idle, WaitingForFeedback, LatchedFault };
struct Result {State state; Fault fault; Intent proposed; Feedback feedback;};

// Offline supervisor, not a physical safety controller. An explicit request
// is consumed once. It never automatically sends a second stage-change request.
// Feedback timeout is in simulation samples, not calibrated physical time.
class Supervisor {
 public:
  explicit constexpr Supervisor(unsigned timeout_samples=10):timeout_(timeout_samples?timeout_samples:1) {}
  Result step(const Sample &s,std::optional<Stage> requested=std::nullopt) {
    const auto observed=decode(s);
    const auto error=fault(s);
    if (error!=Fault::None && state_!=State::LatchedFault) latch(error);
    if (state_==State::LatchedFault) return {state_,fault_,Intent::None,observed};
    // Independent conservative simulation policy: a change in run feedback
    // must correspond to an outstanding start/stop proposal. Initial valid
    // feedback establishes a baseline, but does not authorize an action.
    // This is NOT a proven original-firmware rule or physical interlock.
    if (last_observed_ && observed.stage) {
      const bool was_running=*last_observed_!=Stage::Off;
      const bool is_running=*observed.stage!=Stage::Off;
      if (was_running!=is_running) {
        const bool expected=state_==State::WaitingForFeedback &&
          (is_running?pending_==Intent::StartCandidate:pending_==Intent::StopCandidate);
        if (!expected) {
          latch(Fault::UnexpectedRunTransition);
          return {state_,fault_,Intent::None,observed};
        }
      }
    }
    last_observed_=observed.stage;
    if (state_==State::WaitingForFeedback) {
      // Start/stop needs corresponding feedback. A stage request only needs a
      // change to another valid running stage. The separately tested B58
      // cycle order is used by stage_cycle_plan, not this generic supervisor.
      const bool changed=observed.stage!=baseline_;
      const bool confirmed=(pending_==Intent::StopCandidate && observed.stage==Stage::Off)
         || (pending_==Intent::StartCandidate && observed.kind==FeedbackKind::Running)
         || (pending_==Intent::StageChangeCandidate && observed.kind==FeedbackKind::Running && changed);
      if (confirmed) { state_=State::Idle; pending_=Intent::None; }
      else if (++waited_>=timeout_) latch(Fault::FeedbackTimeout);
      return {state_,fault_,Intent::None,observed}; // ignore queued requests
    }
    if (!requested||!observed.stage||*requested==*observed.stage)
      return {state_,fault_,Intent::None,observed};
    // Stage enum is expected to contain only a valid typed value.
    if (static_cast<unsigned>(*requested)>3) return {state_,fault_,Intent::None,observed};
    pending_=*requested==Stage::Off?Intent::StopCandidate:
      *observed.stage==Stage::Off?Intent::StartCandidate:Intent::StageChangeCandidate;
    baseline_=observed.stage; waited_=0; state_=State::WaitingForFeedback;
    return {state_,fault_,pending_,observed};
  }
  // Explicit acknowledgement accepted only at a valid, observed OFF state.
  // No automatic restart or retained request after acknowledgement.
  bool acknowledge(const Sample &s) {
    if (state_!=State::LatchedFault||fault(s)!=Fault::None||decode(s).stage!=Stage::Off) return false;
    state_=State::Idle;fault_=Fault::None;pending_=Intent::None;waited_=0;baseline_.reset();last_observed_=Stage::Off;
    return true;
  }
 private:
  void latch(Fault f) {state_=State::LatchedFault;fault_=f;pending_=Intent::None;}
  unsigned timeout_,waited_=0;
  State state_=State::Idle;
  Fault fault_=Fault::None;
  Intent pending_=Intent::None;
  std::optional<Stage> baseline_,last_observed_;
};
} // namespace esphome::venta_panel::fan_model


