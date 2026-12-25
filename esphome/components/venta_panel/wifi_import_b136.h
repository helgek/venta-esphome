#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

// Reads the home Wi-Fi saved by the original firmware. Works on raw flash reads
// only: no NVS library call, no init, write or erase. Never log these values.
namespace esphome::venta_panel::wifi_import_b136 {
struct Credentials {
  std::array<char,33> ssid{};
  std::array<char,65> password{};
  void wipe(){
    volatile char *p=ssid.data();for(size_t i=0;i<ssid.size();++i)p[i]=0;
    p=password.data();for(size_t i=0;i<password.size();++i)p[i]=0;
  }
  ~Credentials(){wipe();}
};
// Safe to show or log: contains no credential, name or length.
enum class Outcome:uint8_t {NotRun,Imported,NoneSaved,Unreadable,Invalid};
constexpr const char *outcome_name(Outcome o){
  switch(o){case Outcome::Imported:return "Taken over from original firmware";case Outcome::NoneSaved:return "No saved Wi-Fi found";
    case Outcome::Unreadable:return "Saved data unreadable";case Outcome::Invalid:return "Saved Wi-Fi not usable";default:return "Not checked";}
}
inline constexpr size_t page_size=4096,entry_size=32,entries=126;
inline uint32_t crc(const uint8_t *d,size_t n,uint32_t c=0xffffffffu){
  c=~c;while(n--){c^=*d++;for(unsigned i=0;i<8;++i)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}return ~c;
}
inline uint32_t u32(const uint8_t *p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
inline bool entry_ok(const uint8_t *e){return u32(e+4)==crc(e+8,24,crc(e,4));}
inline bool key_is(const uint8_t *e,const char *k){return std::strncmp(reinterpret_cast<const char *>(e+8),k,16)==0;}

// Reader: bool(uint32_t offset, uint8_t *out, size_t length), relative to the partition.
template<class Reader> class Scan {
 public:
  Scan(Reader &r,size_t size):read_(r),pages_(size/page_size){}
  Outcome run(Credentials &out){
    out.wipe();
    uint8_t ns=0;
    if(!each([&](const uint8_t *e,uint32_t,unsigned){
      if(e[0]==0&&e[1]==0x01&&key_is(e,"nvs.net80211"))ns=e[24];
    }))return Outcome::Unreadable;
    if(!any_page_)return Outcome::Unreadable;
    if(!ns||ns==0xff)return Outcome::NoneSaved;
    std::array<uint8_t,36> s{};std::array<uint8_t,65> p{};size_t sn=0,pn=0;
    const bool ok=blob(ns,"sta.ssid",s.data(),s.size(),sn)&&blob(ns,"sta.pswd",p.data(),p.size(),pn);
    // A missing password entry is not an open network; that one is stored as zeros.
    Outcome o=!ok?Outcome::Unreadable:!sn?Outcome::NoneSaved:!pn?Outcome::Invalid:take(s.data(),sn,p.data(),pn,out);
    volatile uint8_t *v=s.data();for(size_t i=0;i<s.size();++i)v[i]=0;
    v=p.data();for(size_t i=0;i<p.size();++i)v[i]=0;
    return o;
  }
 private:
  static Outcome take(const uint8_t *s,size_t sn,const uint8_t *p,size_t pn,Credentials &out){
    // Driver layout: 32-bit length followed by the name.
    if(sn!=36)return Outcome::Invalid;
    const uint32_t n=u32(s);
    // The driver writes all-ones placeholders before the first setup.
    if(n==0||n==0xffffffffu)return Outcome::NoneSaved;
    if(n>32)return Outcome::Invalid;
    for(uint32_t i=0;i<n;++i)if(s[4+i]<32||s[4+i]==127)return Outcome::Invalid;
    size_t m=0;while(m<pn&&p[m])++m;
    // Open network, 8 to 63 characters, or a 64 digit key.
    if(m&&(m<8||m>64))return Outcome::Invalid;
    for(size_t i=0;i<m;++i)if(p[i]<32||p[i]>126)return Outcome::Invalid;
    std::memcpy(out.ssid.data(),s+4,n);std::memcpy(out.password.data(),p,m);
    return Outcome::Imported;
  }
  // Newest valid value wins: highest page sequence, then highest position.
  bool blob(uint8_t ns,const char *key,uint8_t *out,size_t cap,size_t &length){
    bool found=false,bad=false;uint32_t best_seq=0;unsigned best_i=0;length=0;
    std::array<uint8_t,96> d{};
    const bool ok=each([&](const uint8_t *e,uint32_t page,unsigned i){
      // Whole blob in one chunk; these values never exceed 65 bytes.
      if(e[0]!=ns||!key_is(e,key)||(e[1]!=0x42&&e[1]!=0x41))return;
      if(found&&(seq_<best_seq||(seq_==best_seq&&i<best_i)))return;
      const size_t n=size_t(e[24])|size_t(e[25])<<8,room=(n+entry_size-1)/entry_size;
      if(n>cap||n>d.size()||e[2]!=room+1||i+e[2]>entries){bad=true;return;}
      if(n&&!read_(uint32_t(page*page_size+64+(i+1)*entry_size),d.data(),n)){bad=true;return;}
      if(crc(d.data(),n)!=u32(e+28)){bad=true;return;}
      std::memset(out,0,cap);std::memcpy(out,d.data(),n);
      found=true;bad=false;best_seq=seq_;best_i=i;length=n;
    });
    volatile uint8_t *v=d.data();for(size_t i=0;i<d.size();++i)v[i]=0;
    return ok&&!bad;
  }
  template<class F> bool each(F f){
    any_page_=false;
    for(uint32_t page=0;page<pages_;++page){
      uint8_t h[64];
      if(!read_(uint32_t(page*page_size),h,sizeof(h)))return false;
      const uint32_t state=u32(h);
      if(state!=0xfffffffeu&&state!=0xfffffffcu&&state!=0xfffffff8u)continue;
      if(crc(h+4,24)!=u32(h+28))continue;
      any_page_=true;seq_=u32(h+4);
      for(unsigned i=0;i<entries;){
        if(((h[32+i/4]>>(2*(i%4)))&3u)!=2u){++i;continue;}
        uint8_t e[entry_size];
        if(!read_(uint32_t(page*page_size+64+i*entry_size),e,sizeof(e)))return false;
        if(!entry_ok(e)||e[2]==0||e[2]>entries-i){++i;continue;}
        f(e,page,i);i+=e[2];
      }
    }
    return true;
  }
  Reader &read_;uint32_t pages_;uint32_t seq_=0;bool any_page_=false;
};
template<class Reader> inline Outcome import(Reader &&r,size_t size,Credentials &out){return Scan<Reader>(r,size).run(out);}
}
