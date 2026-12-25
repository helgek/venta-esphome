#pragma once
#include <cstdint>
#include <optional>

// Offline policy. Inputs require independently validated observations, not
// merely a deasserted warning pin. No hardware mapping or motor commands.
namespace esphome::venta_panel::refill_recovery {
enum class Water:uint8_t {Unknown, Dry, Present};
struct Sample {
  uint64_t id;
  Water water;
  bool enclosure_closed, off_verified, fresh_healthy, other_fault;
};
class Policy {
 public:
  static constexpr unsigned kRequired=3;
  void begin(bool isolated_qualified_water_fault) {
    active_=true; auto_eligible_=isolated_qualified_water_fault;
    count_=0;last_.reset();
  }
  void reset() {active_=false;auto_eligible_=false;count_=0;last_.reset();}
  void observe(const Sample &s) {
    if(!active_) return;
    // Other faults require an explicit acknowledgement, even if later clear.
    if(s.other_fault) auto_eligible_=false;
    const bool qualified=s.water==Water::Present&&s.enclosure_closed&&s.off_verified&&s.fresh_healthy&&!s.other_fault;
    if(!qualified) count_=0;
    if(last_&&s.id<=*last_) {if(s.id<*last_){count_=0;auto_eligible_=false;} return;}
    last_=s.id;
    if(!qualified) return;
    if(count_<kRequired) ++count_;
  }
  bool active() const {return active_;}
  unsigned count() const {return count_;}
  bool ready() const {return active_&&count_==kRequired;}
  bool auto_clear() const {return ready()&&auto_eligible_;}
  const char *state_name() const {
    if(!active_) return "Inactive";
    if(ready()) return auto_eligible_?"Refill verified":"Manual acknowledgement required";
    return auto_eligible_?"Waiting for verified refill":"Waiting for verification; manual acknowledgement required";
  }
 private:
  bool active_=false,auto_eligible_=false;
  unsigned count_=0;
  std::optional<uint64_t> last_;
};
} // namespace esphome::venta_panel::refill_recovery

