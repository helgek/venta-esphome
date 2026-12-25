#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
// In-RAM, per-boot, read-only snapshot. No content or digest leaves Monitor.
namespace esphome::venta_panel::shared_read_monitor {
inline constexpr std::array<uint32_t,3> region_sizes{0x5000,0x8000,0x28000};
inline constexpr uint32_t chunk_bytes=1024;
enum class Status:uint8_t {NotStarted,Stable,Changed,ReadError,Denied};
class Monitor {
  using Digests=std::array<std::array<uint8_t,32>,3>;
  Digests baseline_{};
  Status status_=Status::NotStarted;
  template<class SHA,class Reader,class Gate>
  static Status sample(Reader &reader,Gate &gate,Digests &out) {
    if(!gate())return Status::Denied;
    uint8_t bytes[chunk_bytes]{};
    for(size_t region=0;region<region_sizes.size();++region) {
      SHA hash;
      if(!hash.start())return Status::ReadError;
      for(uint32_t off=0;off<region_sizes[region];off+=chunk_bytes) {
        if(!gate())return Status::Denied;
        if(!reader(region,off,bytes,chunk_bytes)||!hash.update(bytes,chunk_bytes))return Status::ReadError;
      }
      if(!hash.finish(out[region].data()))return Status::ReadError;
    }
    return gate()?Status::Stable:Status::Denied;
  }
 public:
  Status status()const{return status_;}
  template<class SHA,class Reader,class Gate>
  Status begin(Reader &reader,Gate &gate) {
    if(status_!=Status::NotStarted)return status_; // Never replace an accepted baseline.
    status_=sample<SHA>(reader,gate,baseline_);
    return status_;
  }
  template<class SHA,class Reader,class Gate>
  Status check(Reader &reader,Gate &gate) {
    if(status_!=Status::Stable)return status_;
    Digests now{};
    status_=sample<SHA>(reader,gate,now);
    if(status_==Status::Stable&&now!=baseline_)status_=Status::Changed;
    return status_; // Any change or error latches until reboot.
  }
};
}
