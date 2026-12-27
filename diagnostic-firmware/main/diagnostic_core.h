#pragma once
// Venta Diagnostic Firmware: everything that can be tested on a PC.
// What a backup contains, the technical report and the manifest. No writes, no pins.
#include "../../esphome/venta_backup_export.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>
namespace venta_diag {
inline constexpr uint32_t boot_at=0x1000,table_at=0x8000,table_end=0x9000;
struct Part {std::string label;unsigned type=0,subtype=0;uint32_t address=0,size=0,used=0;bool encrypted=false,own=false,original=false;};
struct App {std::string label,version,project,idf,built,sha256;uint32_t address=0,bytes=0;bool valid=false,own=false,original=false;};
struct Facts {
  std::string model,own_version,mac_prefix;
  unsigned chip_model=0,chip_revision=0,cores=0,features=0;uint32_t flash_id=0,flash_bytes=0,running_at=0,next_at=0;
  bool flash_encrypted=false,secure_boot=false,can_return=false;
  std::vector<Part> parts;std::vector<App> apps;
};
// Text from a foreign image or from the form: harmless characters only.
inline std::string clean(std::string_view s,size_t max=31){
  std::string o;for(char c:s){if(!c||o.size()>=max)break;
    o+=(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='-'||c=='_'||c=='+'||c=='/'||c==' '?c:'?';}
  return o;
}
inline std::string known(std::string_view s){auto o=clean(s);return o.empty()?"unknown":o;}
// Appended SHA-256 of the one original program that has been examined so far.
inline constexpr std::string_view reviewed_1006="f1431d5ee55c0b55874f2b7e24cb71a0acc815df41702a961c1fbb5fefc623a3";
inline const char *chip_name(unsigned m){
  switch(m){case 1:return "ESP32";case 2:return "ESP32-S2";case 5:return "ESP32-C3";case 9:return "ESP32-S3";case 12:return "ESP32-C2";case 13:return "ESP32-C6";default:return "other";}
}
inline const char *kind(unsigned type,unsigned sub){
  if(type==0)return sub==0?"app, factory":sub>=0x10&&sub<0x20?"app, OTA slot":"app";
  if(type!=1)return "own type";
  switch(sub){case 0:return "data, OTA selection";case 1:return "data, PHY";case 2:return "data, NVS";case 3:return "data, core dump";case 4:return "data, NVS keys";case 5:return "data, eFuse";
    case 0x81:return "data, FAT";case 0x82:return "data, SPIFFS";case 0x83:return "data, LittleFS";default:return "data";}
}
// The layout of the AH510 with the Venta Original Firmware 1.0.0.6.
inline bool ah510_layout(const std::vector<Part> &p){
  struct R{unsigned t,s;uint32_t a,n;};
  static constexpr R r[]={{1,2,0x9000,0x5000},{1,0,0xe000,0x2000},{0,0x10,0x10000,0x1e0000},{0,0x11,0x1f0000,0x1e0000},{1,0x82,0x3d0000,0x8000},{1,0x82,0x3d8000,0x28000}};
  if(p.size()!=6)return false;
  for(size_t i=0;i<6;++i)if(p[i].type!=r[i].t||p[i].subtype!=r[i].s||p[i].address!=r[i].a||p[i].size!=r[i].n)return false;
  return true;
}
// Backup without Wi-Fi data: an allowlist of complete programs and the start selection. Settings, file
// systems, unknown areas and gaps are never copied. A program slot is copied only up to the end of its
// program (`used`, whole 4 KB sectors), because other data can be stored behind it.
inline bool shared_part(const Part &p){return !p.own&&((p.type==0&&p.used)||(p.type==1&&p.subtype==0));}
inline bool copied(uint32_t at,uint32_t n,bool with_wifi,const Facts &f){
  if(!n||at>f.flash_bytes||n>f.flash_bytes-at)return false;
  if(with_wifi)return true;
  if(f.parts.empty())return false; // no table, no safe selection
  const uint32_t end=at+n;
  if(at>=table_at&&end<=table_end)return true;
  for(const auto &p:f.parts)if(at<p.address+p.size&&end>p.address)return shared_part(p)&&at>=p.address&&end<=p.address+(p.type==0?p.used:p.size);
  // Boot loader: only up to the table and only where no partition begins earlier.
  return at>=boot_at&&end<=table_at;
}
inline std::string report(const Facts &f){
  char b[260];auto yes=[](bool v){return v?"yes":"no";};
  std::string o="# Venta technical report\n\n- Model on the label: "+(f.model.empty()?"please add":f.model)+
    "\n- Memory layout: "+(ah510_layout(f.parts)?"same as AH510":f.parts.empty()?"not readable":"different from AH510")+
    "\n- Way back to the Venta Original Firmware: "+(f.can_return?"available":"not available")+"\n\n## Programs\n";
  for(const auto &a:f.apps){
    o+="\n### "+known(a.label)+(a.original?" (Venta Original Firmware)":a.own?" (this diagnostic firmware)":" (older or unused)")+"\n\n";
    if(!a.valid){o+="- No complete program\n";continue;}
    std::snprintf(b,sizeof(b),"- Address: 0x%lx\n- Program size: %lu bytes\n",(unsigned long)a.address,(unsigned long)a.bytes);o+=b;
    if(a.sha256==reviewed_1006)o+="- Recognised: Venta Original Firmware 1.0.0.6 of the AH510\n";
    o+="- Version: "+known(a.version)+"\n- Program name: "+known(a.project)+"\n- Built with ESP-IDF: "+known(a.idf)+"\n- Built on: "+known(a.built)+"\n- Check sum (SHA-256): "+(a.sha256.empty()?"not available":a.sha256)+"\n";
  }
  std::snprintf(b,sizeof(b),"\n## Chip\n\n- Chip: %s (%u), revision %u.%u, %u cores\n- Chip features: 0x%x\n- Flash: %lu MB, chip 0x%06lx\n",chip_name(f.chip_model),f.chip_model,f.chip_revision/100,f.chip_revision%100,f.cores,f.features,(unsigned long)(f.flash_bytes>>20),(unsigned long)f.flash_id);o+=b;
  o+=std::string("- Flash encryption: ")+yes(f.flash_encrypted)+"\n- Secure boot: "+yes(f.secure_boot)+"\n- First half of the MAC address: "+f.mac_prefix;
  std::snprintf(b,sizeof(b),"\n- Running from: 0x%lx, next start from: 0x%lx\n\n## Memory\n\n```\nstart     end       size       name             kind\n",(unsigned long)f.running_at,(unsigned long)f.next_at);o+=b;
  uint32_t end=0;auto row=[&](uint32_t from,uint32_t to,const std::string &t){std::snprintf(b,sizeof(b),"0x%06lx  0x%06lx  %6lu KB  ",(unsigned long)from,(unsigned long)to,(unsigned long)((to-from)>>10));o+=b+t+"\n";};
  for(const auto &p:f.parts){
    if(end&&p.address>end)row(end,p.address,"(not assigned)");
    char t[120];std::snprintf(t,sizeof(t),"%-16s type %u/%u, %s%s",known(p.label).substr(0,16).c_str(),p.type,p.subtype,kind(p.type,p.subtype),p.encrypted?", encrypted":"");
    end=p.address+p.size;row(p.address,end,t);}
  if(f.parts.empty())o+="not available\n";else if(f.flash_bytes>end)row(end,f.flash_bytes,"(not assigned)");
  o+="```\n\n## Connected parts\n\nNot examined. The diagnostic firmware does not touch the fan, display, keys or sensors.\n\nVenta Diagnostic Firmware "+f.own_version+"\n";
  return o;
}
inline std::string manifest(const Facts &f,bool with_wifi,const char *sha){
  char b[400];auto yes=[](bool v){return v?"true":"false";};
  std::snprintf(b,sizeof(b),"{\"schema\":\"venta-diagnostic-v1\",\"chip\":\"%s\",\"flash_bytes\":%lu,\"sha256\":\"%s\",\"contains_wifi_data\":%s,\"flash_encrypted\":%s,\"memory_layout_ah510\":%s,\"way_back\":%s,\"decrypted\":%s,\"partitions\":[",
    chip_name(f.chip_model),(unsigned long)f.flash_bytes,sha,yes(with_wifi),yes(f.flash_encrypted),yes(ah510_layout(f.parts)),yes(f.can_return),yes(f.flash_encrypted&&!with_wifi));
  std::string o=b;bool first=true;
  for(const auto &p:f.parts){
    std::snprintf(b,sizeof(b),"%s{\"label\":\"%s\",\"type\":%u,\"subtype\":%u,\"address\":%lu,\"size\":%lu,\"encrypted\":%s,\"copied\":%s,\"original\":%s,\"own\":%s}",first?"":",",known(p.label).c_str(),p.type,p.subtype,
      (unsigned long)p.address,(unsigned long)p.size,yes(p.encrypted),yes(with_wifi||shared_part(p)),yes(p.original),yes(p.own));o+=b;first=false;}
  return o+"]}\n";
}
// Home network first, the hotspot only when that does not work. After the change it stays with the hotspot,
// because searching for the home network would disturb a download there.
class Route {
 public:
  static constexpr uint32_t first_ms=45000,lost_ms=60000;
  explicit Route(bool saved=false):home_(saved){}
  bool home()const{return home_;}
  // True once, when the hotspot has to open.
  bool tick(bool connected,uint32_t now){
    if(!home_)return false;
    if(connected){seen_=true;since_=now;return false;}
    if(uint32_t(now-since_)<(seen_?lost_ms:first_ms))return false;
    home_=false;return true;
  }
 private:
  bool home_,seen_=false;uint32_t since_=0;
};
// Which slot ran before this firmware? Each selection entry holds a counter; ours is the highest one.
struct Select {uint32_t seq;uint8_t label[20];uint32_t state,crc;};
static_assert(sizeof(Select)==32);
inline bool usable(const Select &s){return s.seq&&s.seq!=0xffffffffu&&s.crc==~venta_backup::crc_update(0,reinterpret_cast<const uint8_t*>(&s.seq),4);}
// Index of the slot chosen by the older entry, or -1 when there is none (start from the factory slot).
inline int slot_before(uint32_t a,uint32_t b,unsigned slots,int running){
  if(!slots)return -1;
  const uint32_t lo=std::min(a,b),hi=std::max(a,b);
  for(uint32_t s:{lo,hi})if(s){const int i=int((s-1)%slots);if(i!=running)return i;}
  return -1;
}
inline void hex(const uint8_t *d,char *o){constexpr char h[]="0123456789abcdef";for(size_t i=0;i<32;++i){o[2*i]=h[d[i]>>4];o[2*i+1]=h[d[i]&15];}o[64]=0;}
// One ZIP with the flash copy, manifest, report and check sums. Read twice: a change in between is noticed.
template<class SHA,class Read,class Sink,class Lease>
venta_backup::Result stream(const Facts &f,bool with_wifi,Read &read,Sink &sink,Lease &lease){
  using namespace venta_backup;using R=Result;
  uint8_t d[chunk_size],one[32],two[32];char sum[65];uint32_t crc=~0u;SHA a,b;
  auto get=[&](uint32_t at){if(copied(at,chunk_size,with_wifi,f))return bool(read(at,d,chunk_size));std::memset(d,0xff,chunk_size);return true;};
  if(!f.flash_bytes||f.flash_bytes%chunk_size||!lease()||!a.start())return R::denied;
  for(uint32_t at=0;at<f.flash_bytes;at+=chunk_size){if(!lease())return R::denied;if(!get(at)||!a.update(d,chunk_size))return R::read_failed;crc=crc_update(crc,d,chunk_size);}
  if(!a.finish(one))return R::read_failed;
  hex(one,sum);const std::string text=report(f),man=manifest(f,with_wifi,sum),sums=std::string(sum)+"  firmware.bin\n";
  Record r[]={{"firmware.bin",f.flash_bytes,~crc,0},{"manifest.json",uint32_t(man.size()),crc_of(man.data(),man.size()),0},{"report.md",uint32_t(text.size()),crc_of(text.data(),text.size()),0},{"checksums.sha256",uint32_t(sums.size()),crc_of(sums.data(),sums.size()),0}};
  Zip<Sink,Lease> zip(sink,lease);if(!b.start())return R::read_failed;if(!zip.local(r[0]))return R::sink_failed;
  for(uint32_t at=0;at<f.flash_bytes;at+=chunk_size){if(!get(at)||!b.update(d,chunk_size))return R::read_failed;if(!zip.send(d,chunk_size))return R::sink_failed;}
  if(!b.finish(two)||std::memcmp(one,two,32))return R::changed;
  const std::string *body[]={&man,&text,&sums};
  for(int i=0;i<3;++i)if(!zip.local(r[i+1])||!zip.str(body[i]->data(),body[i]->size()))return R::sink_failed;
  const uint32_t start=zip.position();for(auto &x:r)if(!zip.central(x))return R::sink_failed;
  const uint32_t size=zip.position()-start;
  return zip.u32(0x06054b50)&&zip.u16(0)&&zip.u16(0)&&zip.u16(4)&&zip.u16(4)&&zip.u32(size)&&zip.u32(start)&&zip.u16(0)?R::ok:R::sink_failed;
}
}
