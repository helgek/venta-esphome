#pragma once
#include "fan_model.h"
#include "original_auto_trace.h"
#include <cmath>

namespace esphome::venta_panel::humidity_model {
using fan_model::Stage;
constexpr unsigned kMinTarget=30,kMaxTarget=70;
constexpr bool valid_target(unsigned value) {return value>=kMinTarget&&value<=kMaxTarget;}
struct Reading {float humidity; bool fresh; bool external_permit;};
inline bool valid_reading(const Reading &r) {
  return r.fresh&&r.external_permit&&std::isfinite(r.humidity)&&r.humidity>=0&&r.humidity<=100;
}
// Independent hysteresis proposal derived from observed threshold offsets.
// This is not an exact recreation of the vendor timer/override logic.
constexpr Stage hysteresis(Stage previous,float error) {
  if (error>5) return Stage::Off;
  if (previous==Stage::Off&&error>3) return Stage::Off;
  if (error< -9 || (previous==Stage::Three&&error< -7)) return Stage::Three;
  if (error< -2 || ((previous==Stage::Two||previous==Stage::Three)&&error<0)) return Stage::Two;
  return Stage::One;
}
enum class Mode:uint8_t {Disabled, Automatic, Manual};
enum class Status:uint8_t {Disabled, Ready, Inhibited};
struct Decision {
  Status status;
  std::optional<Stage> recommended;
};
// Only recommends an abstract stage; not wired to the supervisor or hardware.
// Each sample must represent a new independently validated measurement.
// Sample-count stability is a test policy, not a calibrated physical duration.
class Controller {
 public:
  explicit Controller(unsigned stability_samples=3):stable_needed_(stability_samples?stability_samples:1) {}
  bool set_target(unsigned rh) {
    if (!valid_target(rh)) return false;
    target_=rh; reset_pending(); return true;
  }
  unsigned target() const {return target_;}
  bool enable(Mode mode,const Reading &r,Stage manual=Stage::One) {
    if (mode!=Mode::Automatic&&mode!=Mode::Manual) return false;
    if (!valid_reading(r)||manual==Stage::Off||static_cast<unsigned>(manual)>3) return false;
    mode_=mode;manual_=manual;inhibited_=false;current_=Stage::Off;reset_pending();reset_original();
    return true;
  }
  void disable() {mode_=Mode::Disabled;current_=Stage::Off;reset_pending();reset_original();}
  Decision evaluate(const Reading &r) {return evaluate_impl(r,std::nullopt);}
  // Explicit virtual-clock entry point only. The ESP32 preview uses evaluate().
  // The candidate is selected by the original reference, but must still pass
  // the existing validated-reading and three-new-sample stability policy.
  Decision evaluate_virtual_original(const Reading &r,uint32_t virtual_now_ms) {
    return evaluate_impl(r,virtual_now_ms);
  }
 private:
  Decision evaluate_impl(const Reading &r,std::optional<uint32_t> virtual_now_ms) {
    if (mode_==Mode::Disabled) return {Status::Disabled,Stage::Off};
    if (!valid_reading(r)) {inhibited_=true;current_=Stage::Off;reset_pending();reset_original();}
    if (inhibited_) return {Status::Inhibited,std::nullopt};
    auto desired=mode_==Mode::Manual?manual_:hysteresis(current_,r.humidity-float(target_));
    if(mode_==Mode::Automatic&&virtual_now_ms) {
      if(!original_epoch_) {
        original_epoch_=*virtual_now_ms;
        original_state_=original_auto_trace::reset_window(original_state_);
      }
      // Target edits preserve the virtual initial window (unverified vendor assumption).
      const auto decision=original_auto_trace::poll(original_state_,true,target_,
        static_cast<unsigned>(r.humidity),uint32_t(*virtual_now_ms-*original_epoch_));
      if(!decision) {
        inhibited_=true;current_=Stage::Off;reset_pending();reset_original();
        return {Status::Inhibited,std::nullopt};
      }
      original_state_=decision->next;
      desired=decision->requested;
    }
    if (desired==current_) reset_pending();
    else {
      if (desired!=pending_) {pending_=desired;count_=0;}
      if (++count_>=stable_needed_) {current_=desired;reset_pending();}
    }
    return {Status::Ready,current_};
  }
  void reset_original() {original_epoch_.reset();original_state_={};}
  std::optional<uint32_t> original_epoch_;
  original_auto_trace::State original_state_{};
  void reset_pending() {pending_=current_;count_=0;}
  Mode mode_=Mode::Disabled;
  Stage manual_=Stage::One,current_=Stage::Off,pending_=Stage::Off;
  bool inhibited_=false;
  unsigned target_=50,stable_needed_,count_=0;
};
} // namespace esphome::venta_panel::humidity_model
