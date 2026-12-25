#pragma once
#include "refill_recovery.h"

namespace esphome::venta_panel::refill_b102 {
// Host-side integration boundary. No GPIO writes, no motor commands.
// Positive evidence MUST be supplied by an independently qualified producer.
enum class Evidence : uint8_t { Unknown, Blocked, Clear };
enum class Mode : uint8_t { Off, Manual, Automatic };
struct Demand {
  Mode mode=Mode::Off;
  unsigned stage=1, target=50;
  bool sleep=false;
  bool valid() const {
    return (mode==Mode::Off||mode==Mode::Manual||mode==Mode::Automatic)
      &&stage>=1&&stage<=3&&target>=30&&target<=70;
  }
};
struct Observation {
  uint64_t generation=0;
  uint32_t captured_ms=0;
  std::optional<uint8_t> paired_mask; // LOW bits; 255/absent => unknown
  Evidence water=Evidence::Unknown, enclosure=Evidence::Unknown;
  bool independently_stopped=false, other_guards_clear=false;
  bool other_fault_latched=false;
};
enum class State : uint8_t { Idle, Waiting, ReadyManual, Cleared };
struct Result {
  State state;
  bool inhibit_normal_demand;
  bool clear_water_latch;
  // One-shot restoration for the normal policy, never a motor pulse or permit.
  std::optional<Demand> reevaluate;
};
class Coordinator {
 public:
  static constexpr uint32_t min_gap_ms=10, max_gap_ms=100;
  // Must only be entered on an authenticated/qualified water warning event.
  // Non-isolated warnings may be acknowledged, never auto-resume.
  void latch_water(bool isolated, Demand requested) {
    if(active_) { if(!isolated) cancel_auto(); return; }
    active_=true; previous_.reset(); policy_.begin(isolated);
    if(isolated&&requested.valid()&&requested.mode!=Mode::Off) retained_=requested;
    else retained_.reset();
  }
  void cancel_auto() {
    retained_.reset();
    if(active_) {policy_.begin(false); previous_.reset();}
  }
  // B137: a person switched on again after the stop. No automatic resume from here.
  void clear_by_person() {active_=false;policy_.reset();retained_.reset();previous_.reset();}
  void request_off() {retained_.reset();} // explicit OFF while refilling stays off
  Result observe(const Observation &s,uint32_t now,bool acknowledge=false) {
    if(!active_)return {State::Idle,false,false,std::nullopt};
    const bool fresh=uint32_t(now-s.captured_ms)<=max_gap_ms;
    // A matched raw mask supplies negative evidence only; even all HIGH
    // cannot promote Unknown water or enclosure into Clear.
    const bool raw_ok=s.paired_mask&&*s.paired_mask<=63;
    const bool off=raw_ok&&*s.paired_mask==0&&s.independently_stopped;
    const bool clear=fresh&&raw_ok&&off&&s.other_guards_clear&&
      s.water==Evidence::Clear&&s.enclosure==Evidence::Clear&&!s.other_fault_latched;
    if(s.other_fault_latched) cancel_auto();
    if(previous_) {
      if(s.generation<previous_->generation) {
        cancel_auto();
        return waiting();
      }
      if(s.generation==previous_->generation) {
        // Duplicate never adds evidence or consumes an acknowledgement.
        if(!same(s,*previous_)||!clear) invalidate(s);
        return waiting();
      }
      const uint32_t gap=s.captured_ms-previous_->captured_ms;
      if(gap<min_gap_ms||gap>max_gap_ms) {
        invalidate(s);
        return waiting();
      }
    }
    previous_=s;
    policy_.observe({s.generation,
      s.water==Evidence::Clear?refill_recovery::Water::Present:
        s.water==Evidence::Blocked?refill_recovery::Water::Dry:refill_recovery::Water::Unknown,
      s.enclosure==Evidence::Clear,off,clear,s.other_fault_latched});
    if(!clear||!policy_.ready())return waiting();
    if(!policy_.auto_clear()&&!acknowledge)return waiting();
    auto demand=policy_.auto_clear()?retained_:std::nullopt;
    active_=false;policy_.reset();retained_.reset();previous_.reset();
    return {State::Cleared,false,true,demand};
  }
 private:
  static bool same(const Observation&a,const Observation&b) {
    return a.generation==b.generation&&a.captured_ms==b.captured_ms&&a.paired_mask==b.paired_mask&&
      a.water==b.water&&a.enclosure==b.enclosure&&a.independently_stopped==b.independently_stopped&&
      a.other_guards_clear==b.other_guards_clear&&a.other_fault_latched==b.other_fault_latched;
  }
  Result waiting()const {
    return {policy_.ready()?State::ReadyManual:State::Waiting,true,false,std::nullopt};
  }
  void invalidate(const Observation&s) {
    previous_=s;
    // An invalid/gapped observation must reset the count without losing
    // the previous operating request merely because of a sampling gap.
    policy_.observe({s.generation,refill_recovery::Water::Unknown,false,false,false,s.other_fault_latched});
  }
  bool active_=false;
  refill_recovery::Policy policy_;
  std::optional<Observation> previous_;
  std::optional<Demand> retained_;
};
} // namespace esphome::venta_panel::refill_b102
