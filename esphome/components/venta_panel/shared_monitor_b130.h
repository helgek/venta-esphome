#pragma once
#include "shared_read_monitor.h"
#include <array>
namespace esphome::venta_panel::storage_b130 {
using shared_read_monitor::region_sizes;
using shared_read_monitor::chunk_bytes;
enum class Status:uint8_t {NotStarted,Scanning,Stable,Changed,ReadError,Denied,TimedOut};
template<class SHA> class Monitor {
  using Digests=std::array<std::array<uint8_t,32>,3>;
  Digests baseline_{},sample_{};
  SHA hash_;
  Status status_=Status::NotStarted;
  size_t region_=0;
  uint32_t offset_=0,start_=0;
  bool initial_=false;
 public:
  static constexpr uint32_t max_check_ms=5000;
  static constexpr unsigned chunks_per_tick=4;
  Status status()const{return status_;}
  bool start(bool initial,uint32_t now){
    if(status_!=(initial?Status::NotStarted:Status::Stable))return false;
    initial_=initial;region_=0;offset_=0;start_=now;sample_={};
    status_=Status::Scanning;return true;
  }
  template<class Reader,class Gate>
  Status step(Reader &reader,Gate &gate,uint32_t now){
    if(status_!=Status::Scanning)return status_;
    if(!initial_&&uint32_t(now-start_)>=max_check_ms)return status_=Status::TimedOut;
    uint8_t bytes[chunk_bytes]{};
    for(unsigned i=0;i<chunks_per_tick;++i){
      if(!gate())return status_=Status::Denied;
      if(offset_==0&&!hash_.start())return status_=Status::ReadError;
      if(!reader(region_,offset_,bytes,chunk_bytes)||!hash_.update(bytes,chunk_bytes))return status_=Status::ReadError;
      offset_+=chunk_bytes;
      if(offset_==region_sizes[region_]){
        if(!hash_.finish(sample_[region_].data()))return status_=Status::ReadError;
        if(!initial_&&sample_[region_]!=baseline_[region_])return status_=Status::Changed;
        offset_=0;
        if(++region_==region_sizes.size()){
          if(!gate())return status_=Status::Denied;
          if(initial_)baseline_=sample_;
          return status_=Status::Stable;
        }
      }
    }
    return status_;
  }
};
}
