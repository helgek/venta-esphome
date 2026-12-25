#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
// Read-only whole-slot qualification. Reader and live gate must be internal
// dependencies checking the exact app0 partition and current boot state.
namespace esphome::venta_panel::app0_integrity {
inline constexpr uint32_t slot_bytes=0x1e0000;
inline constexpr size_t chunk_bytes=1024;
inline constexpr char historical_sha[]="68e82cad5947313334c600746ffba821a3e431c26ce574ed46bc2682a15715d8";
enum class Result:uint8_t {Match,Denied,ReadFailed,Mismatch};
template<class SHA,class Reader,class Gate>
Result verify_against(Reader &read,Gate &gate,const char *expected) {
  if(!gate())return Result::Denied;
  if(!expected||std::strlen(expected)!=64)return Result::Mismatch;
  SHA sha;
  if(!sha.start())return Result::ReadFailed;
  uint8_t bytes[chunk_bytes],out[32]{};
  for(uint32_t off=0;off<slot_bytes;off+=chunk_bytes) {
    if(!gate())return Result::Denied;
    if(!read(off,bytes,chunk_bytes)||!sha.update(bytes,chunk_bytes))return Result::ReadFailed;
  }
  if(!gate())return Result::Denied;
  if(!sha.finish(out))return Result::ReadFailed;
  if(!gate())return Result::Denied;
  const char hex[]="0123456789abcdef";
  unsigned mismatch=0;
  for(size_t i=0;i<32;++i) {
    mismatch|=hex[out[i]>>4]^expected[i*2];
    mismatch|=hex[out[i]&15]^expected[i*2+1];
  }
  return mismatch?Result::Mismatch:Result::Match;
}
template<class SHA,class Reader,class Gate>
Result verify(Reader &r,Gate &g){return verify_against<SHA>(r,g,historical_sha);}
}
