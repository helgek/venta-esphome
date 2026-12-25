#pragma once
#include "fan_model.h"
#include <cstdint>
#include <optional>

// Pure static reference for original 0x400d388c, 0x400d3abd–0x400d3b85.
// Not a replacement control policy: no GPIO, plant, safety permit, retry or timer source.
// The caller supplies the original integer RH byte and elapsed ms from its reset event.
namespace esphome::venta_panel::original_auto_trace {
using fan_model::Stage;
constexpr uint64_t kInitialHoldMs=60000;
struct State {
  Stage previous=Stage::Off;
  bool first=false;
  bool elapsed_latched=false;
};
struct Decision { Stage requested; State next; };
constexpr bool valid_stage(Stage stage) {return static_cast<unsigned>(stage)<=3;}
// The original mode activation/local power toggle sets both flags; previous is retained.
constexpr State reset_window(State s) {
  s.first=true; s.elapsed_latched=false; return s;
}
constexpr std::optional<Decision> poll(State s, bool automatic,
                                       unsigned target, unsigned humidity,
                                       uint64_t elapsed_ms) {
  if(!automatic || target<30 || target>70 || humidity>100 || !valid_stage(s.previous))
    return std::nullopt;
  const int d=int(humidity)-int(target);
  Stage requested=Stage::Off;
  const auto high=[&]() {return s.elapsed_latched?Stage::Off:Stage::One;};
  if(d>5) requested=high();
  else if(d>=0) {
    requested=(d>3&&s.previous!=Stage::One&&!s.first)?high():Stage::One;
  } else if(d>=-7) {
    requested=(d>=-2&&s.previous!=Stage::Two&&!s.first)?Stage::One:Stage::Two;
  } else {
    requested=(d>=-9&&s.previous!=Stage::Three&&!s.first)?Stage::Two:Stage::Three;
  }
  // The actual assembly writes the requested stage first, then latches elapsed >60000.
  // Therefore the first poll strictly beyond the threshold still uses the old flag.
  return Decision{requested,State{requested,false,s.elapsed_latched||elapsed_ms>kInitialHoldMs}};
}
} // namespace esphome::venta_panel::original_auto_trace
