#pragma once
#include "fan_model.h"
#ifdef USE_ESP32
#include <driver/gpio.h>
#endif

// Diagnostic only. No GPIO configuration, outputs, interlocks or commands.
// A matched double read is not an atomic sample or proof of electrical safety.
namespace esphome::venta_panel::fan_observation {
using fan_model::Stage;
constexpr std::optional<uint8_t> matching_mask(uint8_t a, uint8_t b) {
  if(a>63 || b>63 || a!=b) return std::nullopt;
  return a;
}
constexpr fan_model::Sample decode_mask(uint8_t mask) {
  return {bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),
          bool(mask&16),bool(mask&32),mask<=63};
}
// Original 0x400d388c checks run first, then stages 3, 2, 1 in priority order.
constexpr Stage original_priority(uint8_t mask) {
  return !(mask&1) ? Stage::Off : (mask&8) ? Stage::Three :
         (mask&4) ? Stage::Two : (mask&2) ? Stage::One : Stage::Off;
}
constexpr const char* strict_label(uint8_t mask) {
  if(mask>63) return "Invalid mask";
  const auto feedback=fan_model::decode(decode_mask(mask));
  switch(feedback.kind) {
    case fan_model::FeedbackKind::Off: return "Off pattern";
    case fan_model::FeedbackKind::MissingStage: return "Run without stage";
    case fan_model::FeedbackKind::Contradictory: return "Contradictory pattern";
    case fan_model::FeedbackKind::Running:
      switch(*feedback.stage) {
        case Stage::One: return "Stage 1 pattern";
        case Stage::Two: return "Stage 2 pattern";
        case Stage::Three: return "Stage 3 pattern";
        default: break;
      }
  }
  return "Invalid mask";
}
#ifdef USE_ESP32
// Inputs are already configured without internal pulls in diagnostic YAML.
inline uint8_t read_mask() {
  constexpr gpio_num_t pins[]={GPIO_NUM_23,GPIO_NUM_19,GPIO_NUM_18,
    GPIO_NUM_17,GPIO_NUM_13,GPIO_NUM_35};
  uint8_t mask=0;
  for(unsigned i=0;i<6;++i)
    if(gpio_get_level(pins[i])==0) mask|=uint8_t(1u<<i);
  return mask;
}
inline std::optional<uint8_t> read_matching_mask() {
  const auto first=read_mask();
  const auto second=read_mask();
  return matching_mask(first,second);
}
#endif
} // namespace esphome::venta_panel::fan_observation

