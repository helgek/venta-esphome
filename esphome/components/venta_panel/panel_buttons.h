#pragma once
#include "panel_protocol.h"

namespace esphome::venta_panel::protocol {
// Tick counts observed in the vendor state machine, not confirmed milliseconds.
// This independent model intentionally discards failed/ambiguous bus reads,
// rather than translating them into any device action.
constexpr unsigned kShortQuietTicks=6, kLongTicks=50, kRearmQuietTicks=11;
enum class KeyState:uint8_t {Idle, Tracking, Lockout};
struct KeyEvent {uint8_t code; Gesture gesture; Intent intent;};
class ButtonTracker {
 public:
  KeyState state() const {return state_;}
  // irq indicates a latched IRQ since the preceding tick. Sample is supplied
  // only after successful simulated selector-write and one-byte read.
  // No I2C or GPIO is performed here; no actuator is connected.
  std::optional<KeyEvent> tick(bool irq, std::optional<uint8_t> sample=std::nullopt) {
    if (state_==KeyState::Lockout) {
      quiet_=irq?0:quiet_+1;
      if (quiet_>=kRearmQuietTicks) {state_=KeyState::Idle;quiet_=0;}
      return std::nullopt;
    }
    if (state_==KeyState::Idle) {
      if (!irq) return std::nullopt;
      if (!valid(sample)) {lockout();return std::nullopt;}
      code_=*sample;elapsed_=quiet_=0;state_=KeyState::Tracking;
      return std::nullopt;
    }
    ++elapsed_;
    if (irq) {
      if (!valid(sample)||*sample!=code_) {lockout();return std::nullopt;}
      quiet_=0;
    } else {
      ++quiet_;
    }
    // A release wins if the short and long boundaries occur together;
    // never emit both gestures for one press.
    if (quiet_>=kShortQuietTicks) {
      state_=KeyState::Idle;
      return event(Gesture::Short);
    }
    if (elapsed_>=kLongTicks) {
      lockout();
      return event(Gesture::Long);
    }
    return std::nullopt;
  }
 private:
  static bool valid(std::optional<uint8_t> s) {
    return s && (decode_action(*s,Gesture::Short)||decode_action(*s,Gesture::Long));
  }
  void lockout() {state_=KeyState::Lockout;quiet_=0;}
  std::optional<KeyEvent> event(Gesture g) const {
    auto i=decode_intent(code_,g);
    if (!i) return std::nullopt;
    return KeyEvent{code_,g,*i};
  }
  KeyState state_=KeyState::Idle;
  unsigned elapsed_=0,quiet_=0;
  uint8_t code_=0;
};
} // namespace esphome::venta_panel::protocol
