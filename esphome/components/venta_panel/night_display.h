#pragma once
#include <cstdint>
#include "panel_protocol.h"

// Pure interaction policy. No display driver, PWM, transport or motor IO.
// Caller supplies validated, debounced touch begin/end and monotonic millis.
// First touch while dark is wake-only for its entire gesture.
namespace esphome::venta_panel::night_display {
// The 2026-12-15 Night Trial physically confirmed that clearing every
// segment, including the standby symbol, produces a dark display.
// This selects a payload only; it is not a brightness/PWM setting.
constexpr protocol::Payload frame_for_visibility(bool visible,
    const protocol::Payload &normal_frame) {
  return visible ? normal_frame : protocol::Payload{};
}
// Running: Manual or Auto without a message or open setting (B138).
enum class Context : uint8_t {Standby, Normal, Sleep, Fault, Running};
class Policy {
 public:
  static constexpr uint32_t kDefaultTimeoutMs=15000;
  static constexpr uint32_t kSleepTimeoutMs=3000;
  constexpr bool set_timeout(uint32_t ms) {
    if(ms<5000||ms>120000) return false;
    timeout_=ms;
    return true;
  }
  constexpr void set_enabled(bool enabled,uint32_t now) {
    if(enabled_==enabled) return;
    enabled_=enabled;
    visible_=!active()||context_==Context::Sleep;
    last_=now;
    allowed_=false; // no gesture crossing a mode change can be dispatched
  }
  // B136: Sleep blackout is chosen separately from the powered-standby switch.
  // Until this is called, Sleep follows the switch as before.
  constexpr void set_sleep_blackout(bool black,uint32_t now) {
    if(separate_&&sleep_black_==black) return;
    separate_=true;sleep_black_=black;
    if(context_==Context::Sleep){visible_=true;last_=now;allowed_=false;}
  }
  // B138 owner choice: also dark while running. A touch or a message shows the display again.
  constexpr void set_running_blackout(bool black,uint32_t now) {
    if(run_black_==black) return;
    run_black_=black;
    if(context_==Context::Running){visible_=true;last_=now;allowed_=false;}
  }
  constexpr bool running_blackout() const {return run_black_;}
  // While the setup hotspot is on, the display stays visible (owner decision, B137).
  constexpr void hold_visible(bool hold,uint32_t now) {
    if(hold_==hold) return;
    hold_=hold;visible_=true;last_=now;
  }
  constexpr uint32_t timeout_ms() const {return timeout_;}
  constexpr bool enabled() const {return enabled_;}
  constexpr bool visible() const {return visible_;}
  // Fault indications, water warnings and open settings remain visible.
  constexpr bool active() const {
    if(hold_) return false;
    if(context_==Context::Sleep) return separate_?sleep_black_:enabled_;
    if(context_==Context::Running) return run_black_;
    return enabled_&&context_==Context::Standby;
  }
  constexpr void set_context(Context next,uint32_t now) {
    if(context_==next) return;
    const bool was_active=active();
    context_=next;
    if(!was_active&&!active()) return;
    visible_=!active()||context_==Context::Sleep||context_==Context::Running;last_=now;allowed_=false;
  }
  constexpr bool allow_gesture() const {return held_&&allowed_;}
  constexpr void tick(uint32_t now) {
    if(active()&&visible_&&!held_&&uint32_t(now-last_)>=(context_==Context::Sleep?kSleepTimeoutMs:timeout_)) visible_=false;
  }
  constexpr void touch_begin(uint32_t now) {
    if(held_) return; // repeated IRQ is not a new press
    tick(now);
    held_=true;
    allowed_=visible_;
    visible_=true;
    last_=now;
  }
  constexpr bool touch_end(uint32_t now) {
    if(!held_) return false;
    const bool dispatch=allowed_;
    held_=false;allowed_=false;last_=now;
    return dispatch;
  }
  // Invalid transport or contact evidence cancels, not a gesture.
  constexpr void cancel_touch(uint32_t now) {
    if(held_) {allowed_=false;last_=now;} // remain blocked until confirmed release
  }
 private:
  uint32_t timeout_=kDefaultTimeoutMs,last_=0;
  Context context_=Context::Standby;
  bool enabled_=false,visible_=true,held_=false,allowed_=false,separate_=false,sleep_black_=false,hold_=false,run_black_=false;
};
} // namespace esphome::venta_panel::night_display
