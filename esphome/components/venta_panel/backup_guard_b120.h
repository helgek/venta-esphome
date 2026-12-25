#pragma once
#include <atomic>
#include <cstdint>
namespace esphome::venta_panel::backup_b120 {
// Single atomic word for readiness and timestamp; zero is always revoked.
// A stalled main loop cannot leave the HTTPS transfer authorized indefinitely.
class Fresh {
 public:
  void publish(bool allowed,uint32_t now){stamp_.store(allowed?(now|1u):0u);}
  bool valid(uint32_t now) const {auto s=stamp_.load();return s&&uint32_t(now-(s&~1u))<=500u;}
 private:std::atomic<uint32_t> stamp_{0};
};
}
