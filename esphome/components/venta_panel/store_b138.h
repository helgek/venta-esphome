#pragma once
#include "address_b138.h"
#include "comfort_b138.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
// Own settings of the replacement firmware, kept at the end of its own program slot. The
// storage areas of the original firmware are never touched.
// Four blocks of 16 records. A change is appended to the current block (about a millisecond,
// possible while the fan turns). Erasing stops the processor for longer and is therefore a
// separate step for the caller, done only at standstill. The newest valid record always counts.
namespace venta_b138 {
inline constexpr size_t api_key_size=32;using ApiKey=std::array<uint8_t,api_key_size>;
struct Settings {
  uint8_t stage=1,target=50,remembered=1,brightness=10; // remembered: 1 Manual, 2 Automatic, 3 Sleep
  uint8_t sleep_display=2,restart_minutes=5;
  uint8_t overwrite=0;             // original may be replaced: 0 no, 1 checked backup, 2 without backup
  bool running_black=false,dim=false,restart=false,resume_power=false,was_on=false,model_confirmed=false;
  uint64_t service=0;              // checkpoint of the cleaning timer
  uint32_t operation=0,seen=0;     // operating time in 10 minutes; manufacturer count already included
  bool wifi_chosen=false;          // the owner has decided which Wi-Fi to use, or to use none
  address_b138::Plan address;      // fixed network address, belongs to the network below
  uint8_t auto_limit=3;            // highest fan speed in Automatic
  uint8_t key_lock=0;              // keys on the device: 0 free, 1 only Power works, 2 none
  int8_t fix_humidity=0,fix_temperature=0; // percent, half degrees
  ApiKey api_key{};                // connection to Home Assistant; all zero: not set
  uint8_t stay=0;                  // running time: 0 trial, 1 one day, 2 permanent
  bool gave_up=false;              // permanent operation ended after repeated crashes
  uint32_t good_build=0;           // build that has once run healthy
  std::string access,ssid,key;     // empty: standard password / no own network
  bool operator==(const Settings &o)const{
    return stage==o.stage&&target==o.target&&remembered==o.remembered&&brightness==o.brightness&&sleep_display==o.sleep_display&&
      restart_minutes==o.restart_minutes&&dim==o.dim&&restart==o.restart&&resume_power==o.resume_power&&was_on==o.was_on&&
      model_confirmed==o.model_confirmed&&overwrite==o.overwrite&&running_black==o.running_black&&service==o.service&&operation==o.operation&&wifi_chosen==o.wifi_chosen&&address==o.address&&auto_limit==o.auto_limit&&key_lock==o.key_lock&&fix_humidity==o.fix_humidity&&fix_temperature==o.fix_temperature&&api_key==o.api_key&&stay==o.stay&&gave_up==o.gave_up&&seen==o.seen&&good_build==o.good_build&&access==o.access&&ssid==o.ssid&&key==o.key;
  }
};
inline bool valid(const Settings &s){
  return s.stage>=1&&s.stage<=3&&s.target>=30&&s.target<=70&&s.remembered>=1&&s.remembered<=3&&s.brightness<=10&&
    s.sleep_display<=2&&s.overwrite<=2&&s.restart_minutes>=1&&s.restart_minutes<=60&&(s.access.empty()||(s.access.size()>=8&&s.access.size()<=63))&&
    s.ssid.size()<=32&&s.key.size()<=64&&(!s.ssid.empty()||s.key.empty())&&address_b138::valid(s.address)&&(!s.address.set()||!s.ssid.empty())&&s.auto_limit>=1&&s.auto_limit<=3&&s.key_lock<=2&&s.stay<=2&&comfort_b138::Correction::valid(s.fix_humidity,s.fix_temperature);
}
inline constexpr uint32_t block_size=4096,record_size=256,per_block=block_size/record_size,blocks=4,area_size=blocks*block_size;
using Record=std::array<uint8_t,record_size>;
inline uint32_t crc(const uint8_t *p,size_t n){uint32_t c=~0u;while(n--){c^=*p++;for(int i=0;i<8;++i)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}return ~c;}
struct Entry {Settings settings;uint32_t generation;};
inline Record encode(const Settings &s,uint32_t generation){
  Record r{};size_t n=0;
  auto u8=[&](uint8_t v){r[n++]=v;};auto num=[&](uint64_t v,int bytes){for(int i=0;i<bytes;++i)u8(uint8_t(v>>(8*i)));};
  auto text=[&](const std::string &t,size_t room){u8(uint8_t(t.size()));std::memcpy(&r[n],t.data(),std::min(t.size(),room));n+=room;};
  for(char c:{'V','S','P','1'})u8(uint8_t(c));
  num(generation,4);u8(s.stage);u8(s.target);u8(s.remembered);u8(s.brightness);u8(s.sleep_display);u8(s.restart_minutes);
  u8(uint8_t(s.dim|s.restart<<1|s.resume_power<<2|s.was_on<<3|s.model_confirmed<<4|s.overwrite<<5|s.running_black<<7));
  num(s.service,8);num(s.good_build,4);text(s.access,63);text(s.ssid,32);text(s.key,64);num(s.operation,4);num(s.seen,4);u8(s.wifi_chosen);
  for(uint32_t v:{s.address.ip,s.address.mask,s.address.gateway,s.address.dns})num(v,4);
  u8(uint8_t((s.key_lock>0)|(3-s.auto_limit)<<1|s.stay<<3|s.gave_up<<5|(s.key_lock==2)<<6));u8(uint8_t(s.fix_humidity));u8(uint8_t(s.fix_temperature)); // zero: as before
  for(uint8_t v:s.api_key)u8(v); // 249 of 252 bytes used
  n=record_size-4;num(crc(r.data(),record_size-4),4);return r;
}
inline std::optional<Entry> decode(const Record &r){
  size_t n=4;auto num=[&](int bytes){uint64_t v=0;for(int i=0;i<bytes;++i)v|=uint64_t(r[n++])<<(8*i);return v;};
  if(std::memcmp(r.data(),"VSP1",4))return {};
  {size_t k=record_size-4;uint32_t c=0;for(int i=0;i<4;++i)c|=uint32_t(r[k+i])<<(8*i);if(c!=crc(r.data(),k))return {};}
  Entry e{};auto &s=e.settings;e.generation=uint32_t(num(4));s.stage=r[n++];s.target=r[n++];s.remembered=r[n++];s.brightness=r[n++];s.sleep_display=r[n++];s.restart_minutes=r[n++];
  const uint8_t f=r[n++];
  s.dim=f&1;s.restart=f&2;s.resume_power=f&4;s.was_on=f&8;s.model_confirmed=f&16;s.overwrite=uint8_t(f>>5&3);s.running_black=f&128;s.service=num(8);s.good_build=uint32_t(num(4));
  bool ok=true;auto text=[&](std::string &t,size_t room){const size_t l=r[n++];if(l>room){ok=false;return;}t.assign(reinterpret_cast<const char*>(&r[n]),l);n+=room;};
  text(s.access,63);if(ok)text(s.ssid,32);if(ok)text(s.key,64);
  if(ok){s.operation=uint32_t(num(4));s.seen=uint32_t(num(4));s.wifi_chosen=r[n++]&1;for(uint32_t *v:{&s.address.ip,&s.address.mask,&s.address.gateway,&s.address.dns})*v=uint32_t(num(4));const uint8_t c=r[n++];s.key_lock=uint8_t(c&1?(c&64?2:1):0);s.stay=uint8_t(c>>3&3);s.gave_up=c&32;s.auto_limit=uint8_t(3-std::min(c>>1&3,3));s.fix_humidity=int8_t(r[n++]);s.fix_temperature=int8_t(r[n++]);for(uint8_t &v:s.api_key)v=r[n++];} // zero in older records
  return ok&&valid(s)?std::optional<Entry>{e}:std::nullopt;
}
enum class Save:uint8_t {Saved,Unchanged,Invalid,NeedsErase,Failed};
// Flash: bool read(offset,data,n), bool program(offset,data,n), bool erase(offset of a block).
template<class Flash> class Store {
 public:
  explicit Store(Flash &f):f_(f){}
  // Reads everything once. No result: first start or both blocks unreadable.
  std::optional<Settings> load(){
    current_.reset();Record r;loaded_=true;
    for(uint32_t i=0;i<blocks*per_block;++i){
      if(!f_.read(i*record_size,r.data(),record_size))continue;
      const auto e=decode(r);
      if(e&&(!current_||int32_t(e->generation-current_->generation)>0)){current_=e;at_=i;}
    }
    return current_?std::optional<Settings>{current_->settings}:std::nullopt;
  }
  Save save(const Settings &s){
    if(!loaded_)load();
    if(!valid(s))return Save::Invalid;
    if(current_&&current_->settings==s)return Save::Unchanged;
    const uint32_t generation=current_?current_->generation+1:1;const Record r=encode(s,generation);
    const uint32_t block=current_?at_/per_block:0;
    // Rest of the current block first, then the next ones that have been prepared.
    for(uint32_t k=0;k<blocks;++k)for(uint32_t b=(block+k)%blocks,i=current_&&!k?at_%per_block+1:0;i<per_block;++i){
      const uint32_t slot=b*per_block+i;
      if(!blank(slot))continue;
      if(!f_.program(slot*record_size,r.data(),record_size))return Save::Failed;
      Record back;if(f_.read(slot*record_size,back.data(),record_size)&&back==r){current_=Entry{s,generation};at_=slot;return Save::Saved;}
    }
    return Save::NeedsErase;
  }
  // Only at standstill, at most one erase per call. Never touches the block with the current record.
  enum class Prepare:uint8_t {Done,Again,Failed};
  Prepare prepare(){
    if(!loaded_)load();
    for(uint32_t k=current_?1:0;k<blocks;++k){
      const uint32_t b=((current_?at_/per_block:0)+k)%blocks;
      if(!block_blank(b))return f_.erase(b*block_size)?Prepare::Again:Prepare::Failed;
    }
    return Prepare::Done;
  }
  // Way back to delivery state: everything gone, also older records. The current one goes last.
  bool forget(){
    if(!loaded_)load();
    const uint32_t last=current_?at_/per_block:0;bool ok=true;
    for(uint32_t k=1;k<=blocks;++k)ok=f_.erase((last+k)%blocks*block_size)&&ok;
    load();return ok&&!current_;
  }
 private:
  bool blank(uint32_t slot){Record r;return f_.read(slot*record_size,r.data(),record_size)&&std::all_of(r.begin(),r.end(),[](uint8_t x){return x==0xff;});}
  bool block_blank(uint32_t b){for(uint32_t i=0;i<per_block;++i)if(!blank(b*per_block+i))return false;return true;}
  Flash &f_;std::optional<Entry> current_;uint32_t at_=0;bool loaded_=false;
};
}
