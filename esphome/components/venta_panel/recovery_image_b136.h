#pragma once
#include "venta_backup_export.h"
#include <algorithm>
namespace venta_backup::recovery_b136 {
constexpr uint32_t flash_size=0x400000;
// reset_settings / retain_settings need the reviewed AH510 memory layout.
// raw_copy: complete flash of an unknown device, nothing left out.
enum class Kind { reset_settings, retain_settings, raw_copy };
inline bool copied(uint32_t offset,uint32_t length,Kind kind){
  if(length==0||offset>flash_size||length>flash_size-offset)return false;
  if(kind==Kind::raw_copy)return true;
  const auto end=offset+length;
  return (offset>=0x1000&&end<=0x9000) ||
         (offset>=0xe000&&end<=0x1f0000) ||
         (kind==Kind::retain_settings&&((offset>=0x9000&&end<=0xe000) ||
                                       (offset>=0x3d0000&&end<=flash_size)));
}
template<class Read> bool read_chunk(Kind kind,Read &read,uint32_t off,uint8_t *p,size_t n){
  // All ranges are 4 KiB aligned. Only allow fixed, aligned 1 KiB reads.
  if(n!=chunk_size||off%chunk_size||off>flash_size-n)return false;
  if(copied(off,uint32_t(n),kind))return read(off,p,n);
  std::memset(p,0xff,n);return true;
}
inline void digest_hex(const uint8_t* d,char* out){
  constexpr char hex[]="0123456789abcdef";
  for(size_t i=0;i<32;++i){out[2*i]=hex[d[i]>>4];out[2*i+1]=hex[d[i]&15];}out[64]=0;
}
template<class SHA,class Read,class Sink,class Lease>
Result stream(Kind kind,Read &read,Sink &sink,Lease &lease){
  uint8_t data[chunk_size],first_digest[32],second_digest[32];
  uint32_t crc=~0u;SHA first;
  if(!lease()||!first.start())return Result::denied;
  for(uint32_t off=0;off<flash_size;off+=chunk_size){
    if(!lease())return Result::denied;
    if(!read_chunk(kind,read,off,data,sizeof(data))||!first.update(data,sizeof(data)))return Result::read_failed;
    crc=crc_update(crc,data,sizeof(data));
  }
  if(!first.finish(first_digest))return Result::read_failed;
  char hex[65],checks[100],manifest[640];digest_hex(first_digest,hex);
  const bool settings=kind!=Kind::reset_settings,raw=kind==Kind::raw_copy;
  int mn=std::snprintf(manifest,sizeof(manifest),
    "{\"schema\":\"venta-original-recovery-candidate-v1\",\"flash_bytes\":4194304,\"offset\":0,\"sha256\":\"%s\","
    "\"contains_shared_settings_regions\":%s,\"esphome_app1_included\":%s,\"efuses_included\":false,"
    "\"original_app_identified\":%s,\"serial_restore_validated\":false,"
    "\"warning\":\"%s\"}\n",hex,settings?"true":"false",raw?"true":"false",raw?"false":"true",
    settings?"Private: may contain passwords, device identifiers and calibration. Never share.":"Shared settings and calibration erased in the image; factory start not validated.");
  int cn=std::snprintf(checks,sizeof(checks),"%s  original-recovery.bin\n",hex);
  if(mn<=0||size_t(mn)>=sizeof(manifest)||cn<=0||size_t(cn)>=sizeof(checks))return Result::read_failed;
  Record r[]={{"original-recovery.bin",flash_size,~crc,0},{"manifest.json",uint32_t(mn),crc_of(manifest,mn),0},
              {"checksums.sha256",uint32_t(cn),crc_of(checks,cn),0}};
  SHA second;if(!second.start())return Result::read_failed;
  Zip<Sink,Lease> zip(sink,lease);if(!zip.local(r[0]))return Result::sink_failed;
  crc=~0u;
  for(uint32_t off=0;off<flash_size;off+=chunk_size){
    if(!lease())return Result::denied;
    if(!read_chunk(kind,read,off,data,sizeof(data))||!second.update(data,sizeof(data)))return Result::read_failed;
    crc=crc_update(crc,data,sizeof(data));if(!zip.send(data,sizeof(data)))return Result::sink_failed;
  }
  if(!second.finish(second_digest)||std::memcmp(first_digest,second_digest,32)||~crc!=r[0].crc)return Result::changed;
  if(!zip.local(r[1])||!zip.str(manifest,mn)||!zip.local(r[2])||!zip.str(checks,cn))return Result::sink_failed;
  auto start=zip.position();for(auto &entry:r)if(!zip.central(entry))return Result::sink_failed;
  return zip.end(start)?Result::ok:Result::sink_failed;
}
}
