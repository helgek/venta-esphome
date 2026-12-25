#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <optional>

// Independent implementation of observed wire-format behavior.
// No ESPHome dependency and no hardware access.
namespace esphome::venta_panel::protocol {
using Payload = std::array<uint8_t, 5>;
using Transaction = std::array<uint8_t, 2>;
using Frame = std::array<Transaction, 8>;
constexpr uint8_t kAddress = 0x38;
constexpr uint8_t kButtonReadSelector = 0x2f;

// Each pair is a separate observed I2C transaction; no initialization/reset.
constexpr Frame encode_frame(const Payload &payload) {
  Frame frame{};
  frame[0] = {0x33, 0};
  frame[1] = {0x31, 0};
  for (std::size_t i = 0; i < payload.size(); ++i)
    frame[i + 2] = {0x32, payload[i]};
  frame[7] = {0x33, 0};
  return frame;
}

// Abstract action IDs inferred from the original dispatch; no actual button
// names, device actions or actuator functionality are assigned.
enum class Gesture : uint8_t { Short, Long };
constexpr std::optional<uint8_t> decode_action(uint8_t code, Gesture gesture) {
  const bool long_press = gesture == Gesture::Long;
  switch (code) {
    case 0x17: return 0;
    case 0x22: return long_press ? 4 : 1;
    case 0x0e: return long_press ? 3 : 2;
    case 0x23: return 5;
    case 0x0d: return 6;
    case 0x24: return long_press ? std::optional<uint8_t>{7} : std::nullopt;
    case 0x0c: return long_press ? 9 : 8;
    default: return std::nullopt;
  }
}

// Semantic candidates are derived from state changes in the dispatcher,
// not physical button labels. This mapping does not execute requests.
enum class Intent : uint8_t {
  TogglePowerRequest, ToggleSecondaryModeCandidate, ToggleAutomaticCandidate,
  EditTargetCandidate, EditSecondarySettingCandidate, Decrease,
  Increase, UnresolvedLongPress, NetworkShortCandidate, NetworkLongCandidate
};
constexpr std::optional<Intent> decode_intent(uint8_t code, Gesture gesture) {
  auto action = decode_action(code, gesture);
  if (!action) return std::nullopt;
  constexpr std::array<Intent,10> intents{
    Intent::TogglePowerRequest, Intent::ToggleSecondaryModeCandidate,
    Intent::ToggleAutomaticCandidate, Intent::EditTargetCandidate,
    Intent::EditSecondarySettingCandidate, Intent::Decrease, Intent::Increase,
    Intent::UnresolvedLongPress, Intent::NetworkShortCandidate, Intent::NetworkLongCandidate
  };
  return intents[*action];
}
}  // namespace esphome::venta_panel::protocol
