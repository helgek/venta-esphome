#pragma once
#include "panel_protocol.h"

namespace esphome::venta_panel::protocol {
// Tick counts observed in the vendor state machine, not confirmed milliseconds.
// This independent model intentionally discards failed/ambiguous bus reads,
// rather than translating them into any device action.
constexpr unsigned kShortQuietTicksB134=6, kRearmQuietTicksB134=11;
constexpr uint32_t kLongHoldMs=3000, kMaxQuietMs=120, kWifiQuietMs=250, kWifiReleaseLongMs=2850;
enum class TimedKeyState:uint8_t {Idle, Tracking, Lockout};
struct TimedKeyEvent {uint8_t code; Gesture gesture; Intent intent;};
constexpr uint32_t kPowerCancelMs=5000; // held longer: way back to the original, never an on/off press
class TimedButtonTrackerB138 {
 public:
  TimedKeyState state() const {return state_;}
  // irq indicates a latched IRQ since the preceding tick. Sample is supplied
  // only after successful simulated selector-write and one-byte read.
  // No I2C or GPIO is performed here; no actuator is connected.
  std::optional<TimedKeyEvent> tick(bool irq, std::optional<uint8_t> sample, uint32_t now) {
    if (state_==TimedKeyState::Lockout) {
      quiet_=irq?0:quiet_+1;
      if (quiet_>=kRearmQuietTicksB134) {state_=TimedKeyState::Idle;quiet_=0;}
      return std::nullopt;
    }
    if (state_==TimedKeyState::Idle) {
      if (!irq) return std::nullopt;
      if (!valid(sample)) {lockout();return std::nullopt;}
      code_=*sample;started_=last_positive_=now;quiet_=0;state_=TimedKeyState::Tracking;
      return std::nullopt;
    }
    if (irq) {
      if (!valid(sample)||*sample!=code_) {lockout();return std::nullopt;}
      quiet_=0;last_positive_=now;
    } else {
      ++quiet_;
    }
    // A release wins if the short and long boundaries occur together;
    // never emit both gestures for one press.
    if (code_==0x17 && quiet_>=kShortQuietTicksB134 && uint32_t(now-last_positive_)>=kMaxQuietMs && uint32_t(last_positive_-started_)>=kPowerCancelMs) {state_=TimedKeyState::Idle;return std::nullopt;}
    if (quiet_>=kShortQuietTicksB134 && uint32_t(now-last_positive_)>=(code_==0x0c?kWifiQuietMs:kMaxQuietMs)) {
      state_=TimedKeyState::Idle;
      // A three-second human hold can end just before the last 20 ms IRQ
      // sample. Only the Wi-Fi key gets bounded release tolerance.
      return event(code_==0x0c&&uint32_t(last_positive_-started_)>=kWifiReleaseLongMs?Gesture::Long:Gesture::Short);
    }
    // Power acts when released, so holding it for ten seconds does not switch the device first.
    if (irq && code_!=0x17 && uint32_t(now-started_)>=kLongHoldMs) {
      lockout();
      return event(Gesture::Long);
    }
    return std::nullopt;
  }
 private:
  static bool valid(std::optional<uint8_t> s) {
    return s && (decode_action(*s,Gesture::Short)||decode_action(*s,Gesture::Long));
  }
  void lockout() {state_=TimedKeyState::Lockout;quiet_=0;}
  std::optional<TimedKeyEvent> event(Gesture g) const {
    auto i=decode_intent(code_,g);
    if (!i) return std::nullopt;
    return TimedKeyEvent{code_,g,*i};
  }
  TimedKeyState state_=TimedKeyState::Idle;
  uint32_t started_=0,last_positive_=0;unsigned quiet_=0;
  uint8_t code_=0;
};
} // namespace esphome::venta_panel::protocol
