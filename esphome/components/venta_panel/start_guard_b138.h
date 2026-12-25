#pragma once
#include <cstdint>
#include <optional>
// Which firmware starts next, once the replacement stays active permanently.
namespace venta_b138 {
enum class Reset:uint8_t {PowerOn,Software,Crash};
enum class Start:uint8_t {Normal,Guarded,GiveUp};
// Lives in memory that survives a crash but not a power cut; its content is random after power-on.
struct CrashCount {
  uint32_t magic,count,check;
  static constexpr uint32_t mark=0x56423138u;
  uint32_t get()const{return magic==mark&&check==~count?count:0;}
  void set(uint32_t n){magic=mark;count=n;check=~n;}
};
inline constexpr uint32_t max_crashes=3;
// Guarded: the original is selected for the next start until this start has proved healthy, so
// that even a complete hang ends in the original after unplugging. Used for a build that has
// never run healthy, and after a crash. A proven build that starts normally changes nothing.
inline Start start(Reset why,CrashCount &c,bool proven){
  const uint32_t n=why==Reset::Crash?c.get()+1:0;c.set(n);
  return n>=max_crashes?Start::GiveUp:n||!proven?Start::Guarded:Start::Normal;
}
// Healthy: everything needed works without a break for a minute. Reported once.
class Health {
 public:
  static constexpr uint32_t needed_ms=60000,forgive_ms=600000;
  bool tick(bool good,uint32_t now){
    if(!good){since_.reset();return false;}
    if(!since_)since_=now;
    if(done_||uint32_t(now-*since_)<needed_ms)return false;
    return done_=true;
  }
  bool healthy()const{return done_;}
  // Crashes far apart must not add up: call c.set(0) once after ten calm minutes.
  bool calm(uint32_t now){if(calm_||!done_||!since_||uint32_t(now-*since_)<forgive_ms)return false;return calm_=true;}
 private:
  std::optional<uint32_t> since_;bool done_=false,calm_=false;
};
// Power key held: warning from 5 s, return to the original at 10 s. Releasing earlier cancels.
class PowerHold {
 public:
  static constexpr uint32_t warn_ms=5000,fire_ms=10000;
  enum class Phase:uint8_t {None,Holding,Warning,Fire};
  Phase tick(bool power_key_down,uint32_t now){
    if(!power_key_down){since_.reset();fired_=false;return Phase::None;}
    if(!since_)since_=now;
    const uint32_t t=now-*since_;
    if(t>=fire_ms){if(fired_)return Phase::Holding;fired_=true;return Phase::Fire;}
    return t>=warn_ms?Phase::Warning:Phase::Holding;
  }
 private:
  std::optional<uint32_t> since_;bool fired_=false;
};
}
