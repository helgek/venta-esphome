#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
// Operating time and cleaning timer of the Venta Original Firmware (10-minute units). They are
// read from its settings file "/eedat" in the partition "eeprom", never written. Host-testable.
namespace venta_counters_b138 {
struct Counters {uint32_t operation=0;uint16_t service=0;};
inline constexpr uint32_t page=256,block=4096,service_max=2016,operation_max=20u*365u*144u;
// Fn: bool(uint32_t offset,uint8_t *out,size_t n). Exactly one valid file is accepted, nothing is guessed.
template<class Fn> std::optional<Counters> read(Fn from,uint32_t size){
  constexpr uint8_t index_flags=0xf8,data_flags=0xfc; // written, complete, not deleted
  if(!size||size%block||size>64*block)return {};
  const uint32_t pages=size/page;std::optional<Counters> found;
  auto n16=[](const uint8_t *p){return uint16_t(p[0]|p[1]<<8);};
  auto n32=[](const uint8_t *p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;};
  for(uint32_t i=0;i<pages;++i){
    if(i%(block/page)==0)continue; // table of the block
    std::array<uint8_t,51> h{};if(!from(i*page,h.data(),h.size()))return {};
    if(!(h[1]&0x80)||n16(&h[2])||h[4]!=index_flags||std::memcmp(&h[13],"/eedat",7))continue;
    if(found||n32(&h[8])!=16)return {};
    const uint32_t at=n16(&h[49]);if(at>=pages||at%(block/page)==0)return {};
    std::array<uint8_t,21> d{};if(!from(at*page,d.data(),d.size()))return {};
    const uint8_t *v=&d[5];
    if(n16(&d[0])!=(n16(&h[0])&0x7fffu)||n16(&d[2])||d[4]!=data_flags)return {};
    Counters c{n32(v+8),n16(v+6)};
    if(v[1]>1||v[2]<1||v[2]>3||v[3]<30||v[3]>70||v[4]>1||v[5]>1||v[13]>10||c.service>service_max||c.operation>operation_max)return {};
    found=c;
  }
  return found;
}
// Both firmwares count only while they run. "seen" is the manufacturer count already included.
struct Merged {uint32_t operation,service,seen;};
inline Merged merge(uint32_t operation,uint32_t service,uint32_t seen,const Counters &o){
  if(o.operation<seen)return {operation,service,o.operation}; // restored from an older backup
  const uint32_t d=o.operation-seen;
  if(!d)return {operation,service,seen};
  // A lower count than the time since then means: cleaned and confirmed in between.
  uint32_t s=o.service<d&&o.service<service_max?o.service:service+d;
  return {operation+d,s>service_max?service_max:s,o.operation};
}
}
