#include "../components/venta_panel/refill_coordinator_b102.h"
#include <cassert>
#include <iostream>
using namespace esphome::venta_panel::refill_b102;
static Observation good(uint64_t gen,uint32_t ms) {
  return {gen,ms,uint8_t(0),Evidence::Clear,Evidence::Clear,true,true,false};
}
static constexpr Demand manual{Mode::Manual,2,55,true};
static constexpr Demand automatic{Mode::Automatic,3,45,false};
static void wait(Result r) {assert(r.inhibit_normal_demand&&!r.clear_water_latch&&!r.reevaluate);}
static Result settle(Coordinator& c,uint64_t gen=1,uint32_t ms=100) {
  wait(c.observe(good(gen,ms),ms));
  wait(c.observe(good(gen+1,ms+20),ms+20));
  return c.observe(good(gen+2,ms+40),ms+40);
}
int main() {
  // Preserves mode and settings, only once, without reboot input.
  for(auto d:{manual,automatic}) {
    Coordinator c;c.latch_water(true,d);
    auto r=settle(c);
    assert(r.clear_water_latch&&r.reevaluate&&r.reevaluate->mode==d.mode&&r.reevaluate->stage==d.stage&&r.reevaluate->target==d.target&&r.reevaluate->sleep==d.sleep);
    r=c.observe(good(4,160),160);assert(!r.clear_water_latch&&!r.reevaluate);
  }
  // All raw masks, including 255, combined with independent evidence states.
  unsigned cases=0;
  for(unsigned mask=0;mask<=255;++mask)
  for(auto water:{Evidence::Unknown,Evidence::Blocked,Evidence::Clear})
  for(auto closure:{Evidence::Unknown,Evidence::Blocked,Evidence::Clear}) {
    Coordinator c;c.latch_water(true,manual);Result r{};
    for(unsigned i=0;i<3;++i) {
      auto s=good(i+1,100+i*20);s.paired_mask=uint8_t(mask);s.water=water;s.enclosure=closure;
      r=c.observe(s,s.captured_ms);
    }
    bool expected=mask==0&&water==Evidence::Clear&&closure==Evidence::Clear;
    assert(r.clear_water_latch==expected&&bool(r.reevaluate)==expected);++cases;
  }
  // OFF or an unrelated fault cannot resurrect the previous demand.
  {Coordinator c;c.latch_water(true,manual);c.request_off();auto r=settle(c);assert(r.clear_water_latch&&!r.reevaluate);}
  {Coordinator c;c.latch_water(false,manual);wait(settle(c));auto r=c.observe(good(4,160),160,true);assert(r.clear_water_latch&&!r.reevaluate);}
  {Coordinator c;c.latch_water(true,manual);auto s=good(1,100);s.other_fault_latched=true;wait(c.observe(s,100));
   wait(settle(c,2,120));auto r=c.observe(good(5,180),180,true);assert(r.clear_water_latch&&!r.reevaluate);}
  // Replay, contradiction, missing sample, stale and excessively fast observations.
  {Coordinator c;c.latch_water(true,manual);auto s=good(1,100);wait(c.observe(s,100));wait(c.observe(s,120));
   s.water=Evidence::Unknown;wait(c.observe(s,120));wait(c.observe(good(2,140),140));wait(c.observe(good(3,160),160));assert(c.observe(good(4,180),180).clear_water_latch);}
  {Coordinator c;c.latch_water(true,manual);wait(c.observe(good(1,100),100));wait(c.observe(good(2,120),120));
   wait(c.observe(good(3,300),300));wait(c.observe(good(4,320),320));wait(c.observe(good(5,340),340));assert(c.observe(good(6,360),360).clear_water_latch);}
  {Coordinator c;c.latch_water(true,manual);wait(c.observe(good(1,100),201));wait(c.observe(good(2,202),202));wait(c.observe(good(3,203),203));}
  {Coordinator c;c.latch_water(true,manual);auto s=good(1,100);s.paired_mask.reset();wait(c.observe(s,100));}
  {Coordinator c;c.latch_water(true,manual);auto s=good(1,100);s.independently_stopped=false;wait(c.observe(s,100));}
  {Coordinator c;c.latch_water(true,manual);auto s=good(1,100);s.other_guards_clear=false;wait(c.observe(s,100));}
  std::cout<<cases<<" raw/evidence combinations and demand, cancellation, timing and one-shot cases passed\n";
}
