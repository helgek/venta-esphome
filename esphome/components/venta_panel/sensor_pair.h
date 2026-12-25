#pragma once
#include <cmath>
#include <cstdint>
#include <optional>

namespace esphome::venta_panel::sensor_pair {
// SHTCx publishes T then RH from the same CRC-checked I2C transaction.
// Independent conservative diagnostic limits, not calibrated appliance policy.
constexpr uint32_t kPairWindowMs = 100;
constexpr uint32_t kFreshWindowMs = 9000;
struct Sample {float temperature, humidity; uint32_t sequence, measured_at;};

class Tracker {
 public:
  void temperature(float value, uint32_t now) {
    pending_ = true;
    pending_temperature_ = value;
    pending_at_ = now;
  }
  std::optional<Sample> humidity(float value, uint32_t now) {
    const bool valid = pending_ && uint32_t(now - pending_at_) <= kPairWindowMs
        && std::isfinite(pending_temperature_) && pending_temperature_ >= -40.0f
        && pending_temperature_ <= 125.0f && std::isfinite(value)
        && value >= 0.0f && value <= 100.0f;
    pending_ = false;
    if (!valid) { latest_.reset(); return {}; }
    latest_ = Sample{pending_temperature_, value, ++sequence_, now};
    return latest_;
  }
  // Called from a periodic monotonic clock; return true on loss of an accepted sample.
  bool expire(uint32_t now) {
    const bool incomplete = pending_ && uint32_t(now - pending_at_) > kPairWindowMs;
    if (incomplete) pending_ = false;
    if (latest_ && (incomplete || uint32_t(now - latest_->measured_at) > kFreshWindowMs)) {
      latest_.reset(); return true;
    }
    return false;
  }
  bool fresh(uint32_t now) const {
    return latest_.has_value() && uint32_t(now - latest_->measured_at) <= kFreshWindowMs
        && (!pending_ || uint32_t(now - pending_at_) <= kPairWindowMs);
  }
  std::optional<Sample> current(uint32_t now) const {
    return fresh(now) ? latest_ : std::nullopt;
  }
 private:
  std::optional<Sample> latest_;
  bool pending_ = false;
  float pending_temperature_ = 0;
  uint32_t pending_at_ = 0, sequence_ = 0;
};
} // namespace esphome::venta_panel::sensor_pair

