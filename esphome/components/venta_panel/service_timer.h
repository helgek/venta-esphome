#pragma once
#include <cstdint>

// Configurable powered-time reminder for the replacement preview. This is
// independent of water, enclosure, motor, network, and operating commands.
// The checkpoint is a value only; no NVS or other storage is accessed here.
namespace esphome::venta_panel::service_timer {
class Timer {
 public:
  static constexpr unsigned default_days=14,min_days=1,max_days=90;
  static constexpr uint64_t day_ms=86400000ull, checkpoint_ms=600000ull;
  static constexpr uint32_t magic=0x56530100u; // VS, format 1
  constexpr unsigned interval_days() const {return days_;}
  constexpr uint64_t elapsed_ms() const {return elapsed_;}
  constexpr uint64_t period_ms() const {return days_*day_ms;}
  constexpr uint64_t remaining_ms() const {
    return elapsed_>=period_ms()?0:period_ms()-elapsed_;
  }
  constexpr bool due() const {return remaining_ms()==0;}
  constexpr bool set_interval(unsigned days) {
    if(days<min_days||days>max_days) return false;
    days_=days;return true;
  }
  constexpr void advance(uint64_t ms) {
    const uint64_t room=max_days*day_ms-elapsed_;
    elapsed_+=ms>room?room:ms;
  }
  constexpr void acknowledge_cleaning() {elapsed_=0;}
  // Store at most once per 10-minute bucket (or interval change/reset).
  // Offline time is not inferred; this may lose one partial bucket at reboot.
  constexpr uint64_t checkpoint() const {
    return (uint64_t(magic|days_)<<32)|(elapsed_/checkpoint_ms);
  }
  constexpr bool restore(uint64_t value) {
    const uint32_t header=uint32_t(value>>32),blocks=uint32_t(value);
    const unsigned days=header&0xffu;
    if((header&0xffffff00u)!=magic||days<min_days||days>max_days||
       blocks>max_days*day_ms/checkpoint_ms) return false;
    days_=days;elapsed_=uint64_t(blocks)*checkpoint_ms;return true;
  }
 private:
  unsigned days_=default_days;
  uint64_t elapsed_=0;
};
} // namespace esphome::venta_panel::service_timer
