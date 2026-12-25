#pragma once
#include "fan_observation.h"

// B61 pure sample qualifier for a future target adapter. This does not read
// GPIO, authorize output or claim safety integrity. Caller supplies paired
// raw observations and a monotonic millisecond clock. One qualified stage
// generation can be consumed once by the cycle planner. RUN evidence is
// independent of the stage bits to support a separate stop arbiter.
namespace esphome::venta_panel::motor_feedback_qualification {
using fan_model::Stage;
struct Reading {
  bool fresh=false; // fresh *qualified* mask, not just a successful raw read
  std::optional<Stage> stage;
  std::optional<bool> run; // independently qualified stable RUN
  std::optional<uint8_t> mask;
  bool warning_seen=false; // immediate matched warning; latch externally
  uint64_t generation=0; // advances only on a distinct qualified full mask
};
class Qualifier {
 public:
  static constexpr uint32_t minimum_gap_ms=10, maximum_gap_ms=100;
  static constexpr unsigned matching_samples=3;
  Reading observe(std::optional<uint8_t> raw,uint32_t now) {
    // The once-per-scheduler-tick caller may see duplicate calls at the
    // same timestamp. A contradictory duplicate invalidates both histories.
    const bool distinct=!last_||now!=*last_;
    const bool gap=last_&&uint32_t(now-*last_)>maximum_gap_ms;
    if(gap)clear_evidence();
    if(!raw||*raw>63) {
      clear_evidence();last_=now;last_raw_.reset();return view(now);
    }
    const bool warning=bool(*raw&0x30);
    if(!distinct) {
      if(last_raw_!=raw)clear_evidence();
      auto r=view(now);r.warning_seen=warning;return r;
    }
    // Frequent calls must not count as separate evidence. A transition
    // invalidates immediately, even when its timing is too short to count.
    if(full_.value!=raw)full_.reset();
    const bool r=bool(*raw&1);
    if(run_.value!=std::optional<bool>{r})run_.reset();
    last_=now;last_raw_=raw;
    update(full_,*raw,now);
    update(run_,r,now);
    if(full_.count>=matching_samples&&full_.last==now)++generation_;
    auto result=view(now);result.warning_seen=warning;return result;
  }
  Reading view(uint32_t now)const {
    Reading out;out.generation=generation_;
    if(!last_||uint32_t(now-*last_)>maximum_gap_ms)return out;
    if(run_.qualified(now))out.run=run_.value;
    if(full_.qualified(now)) {
      out.mask=full_.value;out.fresh=true;
      out.stage=fan_model::decode(fan_observation::decode_mask(*out.mask)).stage;
      out.warning_seen=bool(*out.mask&0x30);
    }
    return out;
  }
  void reset(){clear_evidence();last_.reset();last_raw_.reset();}
 private:
  template<class T> struct Track {
    std::optional<T> value;
    uint32_t last=0;
    unsigned count=0;
    void reset(){value.reset();count=0;}
    bool qualified(uint32_t now)const {
      return count>=matching_samples&&uint32_t(now-last)<=maximum_gap_ms;
    }
  };
  template<class T> static void update(Track<T>& t,T value,uint32_t now) {
    if(!t.value||*t.value!=value||uint32_t(now-t.last)>maximum_gap_ms) {
      t.value=value;t.last=now;t.count=1;return;
    }
    if(uint32_t(now-t.last)<minimum_gap_ms)return;
    t.last=now;if(t.count<matching_samples)++t.count;
  }
  void clear_evidence(){full_.reset();run_.reset();}
  Track<uint8_t> full_{};
  Track<bool> run_{};
  std::optional<uint32_t> last_;
  std::optional<uint8_t> last_raw_;
  uint64_t generation_=0;
};
}
