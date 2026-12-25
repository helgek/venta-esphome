#pragma once
// B14: bounded, read-only ZIP producer. No web route or boot/flash writes.
// Reader, SHA256 implementation, and exclusive authorization lease are trusted
// internal dependencies. Never construct these from request parameters.
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cstdio>

namespace venta_backup {
enum class Mode { local_analysis, private_firmware_only };
enum class Result { ok, denied, identity_mismatch, read_failed, changed, sink_failed };
struct Image { uint32_t bytes; const char *sha256; };
constexpr Image ah510_reference{1254832, "4b00c61c1915aaff71788f744b840d409e991e4654d9f92dd7a413c15849c542"};
constexpr uint32_t slot_size=0x1e0000;
constexpr size_t chunk_size=1024;
inline uint32_t crc_update(uint32_t crc,const uint8_t *p,size_t n) {
  while(n--) { crc^=*p++; for(unsigned i=0;i<8;i++) crc=(crc>>1)^(0xedb88320u & (0u-(crc&1u))); }
  return crc;
}
inline uint32_t crc_of(const char *p,size_t n) {
  return ~crc_update(~0u,reinterpret_cast<const uint8_t*>(p),n);
}
inline bool digest_matches(const uint8_t *digest,const char *expected) {
  static constexpr char hex[]="0123456789abcdef";
  if(!expected || std::strlen(expected)!=64) return false;
  unsigned diff=0;
  for(size_t i=0;i<32;i++) {
    diff|=hex[digest[i]>>4]^expected[i*2]; diff|=hex[digest[i]&15]^expected[i*2+1];
  }
  return diff==0;
}
struct Record { const char *name; uint32_t size,crc,offset; };
template<class Sink,class Lease> class Zip {
  Sink &sink_; Lease &lease_; uint32_t pos_=0;
public:
  Zip(Sink &s,Lease &l):sink_(s),lease_(l){}
  uint32_t position() const { return pos_; }
  bool send(const uint8_t *p,size_t n) {
    if(!lease_() || !sink_(p,n)) return false;
    pos_+=static_cast<uint32_t>(n); return true;
  }
  bool str(const char *p,size_t n) { return send(reinterpret_cast<const uint8_t*>(p),n); }
  bool u16(uint16_t v) { uint8_t p[]={uint8_t(v),uint8_t(v>>8)};return send(p,2); }
  bool u32(uint32_t v) { uint8_t p[]={uint8_t(v),uint8_t(v>>8),uint8_t(v>>16),uint8_t(v>>24)};return send(p,4); }
  bool local(Record &r) {
    r.offset=pos_; auto n=std::strlen(r.name);
    return u32(0x04034b50)&&u16(20)&&u16(0)&&u16(0)&&u16(0)&&u16(33)&&
      u32(r.crc)&&u32(r.size)&&u32(r.size)&&u16(n)&&u16(0)&&str(r.name,n);
  }
  bool central(const Record &r) {
    auto n=std::strlen(r.name);
    return u32(0x02014b50)&&u16(20)&&u16(20)&&u16(0)&&u16(0)&&u16(0)&&u16(33)&&
      u32(r.crc)&&u32(r.size)&&u32(r.size)&&u16(n)&&u16(0)&&u16(0)&&u16(0)&&u16(0)&&
      u32(0)&&u32(r.offset)&&str(r.name,n);
  }
  bool end(uint32_t start) {
    uint32_t size=pos_-start;
    return u32(0x06054b50)&&u16(0)&&u16(0)&&u16(3)&&u16(3)&&u32(size)&&u32(start)&&u16(0);
  }
};
// SHA type: start(), update(bytes,n), finish(out32), all returning bool.
// The lease must exclusively prevent ALL app0 mutations, and remain bound
// to one authenticated, explicitly consented download until completion.
// Never accept a client-supplied image spec. Production wrapper is fixed.
template<class SHA,class Reader,class Sink,class Lease>
Result stream_reviewed_app(Image spec,Mode mode,Reader &read,Sink &sink,Lease &lease) {
  if(!lease() || (mode!=Mode::local_analysis && mode!=Mode::private_firmware_only)) return Result::denied;
  if(!spec.bytes || spec.bytes>slot_size || !spec.sha256 || std::strlen(spec.sha256)!=64)
    return Result::identity_mismatch;
  uint8_t buf[chunk_size], digest[32];
  uint32_t crc=~0u;
  SHA first;
  if(!first.start()) return Result::read_failed;
  for(uint32_t off=0;off<spec.bytes;) {
    size_t n=spec.bytes-off; if(n>chunk_size)n=chunk_size;
    if(!lease())return Result::denied;
    if(!read(off,buf,n)||!first.update(buf,n))return Result::read_failed;
    crc=crc_update(crc,buf,n);off+=n;
  }
  if(!first.finish(digest)||!digest_matches(digest,spec.sha256))return Result::identity_mismatch;
  const char *m=mode==Mode::local_analysis?"local_analysis":"private_firmware_only";
  char manifest[320], checks[100];
  int mn=std::snprintf(manifest,sizeof(manifest),
    "{\"application_bytes\":%lu,\"application_sha256\":\"%s\",\"contains_settings_regions\":false,\"mode\":\"%s\",\"schema\":\"venta-local-app-export-v1\"}\n",
    static_cast<unsigned long>(spec.bytes),spec.sha256,m);
  int cn=std::snprintf(checks,sizeof(checks),"%s  original-app.bin\n",spec.sha256);
  if(mn<=0||size_t(mn)>=sizeof(manifest)||cn<=0||size_t(cn)>=sizeof(checks))return Result::identity_mismatch;
  Record records[]={{"original-app.bin",spec.bytes,~crc,0},
    {"manifest.json",uint32_t(mn),crc_of(manifest,mn),0},
    {"checksums.sha256",uint32_t(cn),crc_of(checks,cn),0}};
  SHA second; if(!second.start())return Result::read_failed;
  Zip<Sink,Lease> zip(sink,lease);
  if(!zip.local(records[0]))return Result::sink_failed;
  crc=~0u;
  for(uint32_t off=0;off<spec.bytes;) {
    size_t n=spec.bytes-off; if(n>chunk_size)n=chunk_size;
    if(!lease())return Result::denied;
    if(!read(off,buf,n)||!second.update(buf,n))return Result::read_failed;
    crc=crc_update(crc,buf,n);
    if(!zip.send(buf,n))return Result::sink_failed;
    off+=n;
  }
  // No valid central directory or completion marker on a changed image.
  if(!second.finish(digest)||!digest_matches(digest,spec.sha256)||~crc!=records[0].crc)return Result::changed;
  if(!zip.local(records[1])||!zip.str(manifest,mn)||!zip.local(records[2])||!zip.str(checks,cn))return Result::sink_failed;
  auto start=zip.position();
  for(auto &r:records)if(!zip.central(r))return Result::sink_failed;
  return zip.end(start)?Result::ok:Result::sink_failed;
}
} // namespace venta_backup
