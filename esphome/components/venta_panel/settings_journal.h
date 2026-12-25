#pragma once
#include <array>
#include <cstdint>
#include <optional>

// Replacement-owned settings format, independent of vendor EEPROM/NVS.
// No actual storage driver, motor permit, secret, live power or fault state.
namespace esphome::venta_panel::settings_journal {
enum class StandbyMode:uint8_t {Manual=1, Automatic=2, Sleep=3};
struct Preferences {
  unsigned stage=1,target=50;
  StandbyMode mode=StandbyMode::Manual;
  bool night_enabled=false;
  unsigned night_timeout_seconds=15;
};
constexpr bool valid(const Preferences &p) {
  return p.stage>=1&&p.stage<=3&&p.target>=30&&p.target<=70&&
    p.mode>=StandbyMode::Manual&&p.mode<=StandbyMode::Sleep&&
    p.night_timeout_seconds>=5&&p.night_timeout_seconds<=120;
}
constexpr bool operator==(const Preferences &a,const Preferences &b) {
  return a.stage==b.stage&&a.target==b.target&&a.mode==b.mode&&
    a.night_enabled==b.night_enabled&&a.night_timeout_seconds==b.night_timeout_seconds;
}
using Record=std::array<uint8_t,20>;
struct Entry {Preferences prefs;uint32_t generation;};
constexpr uint32_t crc32(const Record &r) {
  uint32_t crc=0xffffffffu;
  for(unsigned i=0;i<16;++i) {
    crc^=r[i];
    for(unsigned b=0;b<8;++b) crc=(crc>>1)^(0xedb88320u&(0u-(crc&1u)));
  }
  return ~crc;
}
constexpr void put32(Record &r,unsigned off,uint32_t v) {
  for(unsigned i=0;i<4;i++)r[off+i]=static_cast<uint8_t>(v>>(8*i));
}
constexpr uint32_t get32(const Record &r,unsigned off) {
  return uint32_t(r[off])|(uint32_t(r[off+1])<<8)|(uint32_t(r[off+2])<<16)|(uint32_t(r[off+3])<<24);
}
constexpr bool magic(const Record &r) {return r[0]=='V'&&r[1]=='S'&&r[2]=='E'&&r[3]=='T';}
constexpr std::optional<Record> encode(const Preferences &p,uint32_t generation) {
  if(!valid(p))return std::nullopt;
  Record r{'V','S','E','T',1,static_cast<uint8_t>(p.stage),static_cast<uint8_t>(p.target),
    static_cast<uint8_t>(p.mode),static_cast<uint8_t>(p.night_enabled),static_cast<uint8_t>(p.night_timeout_seconds)};
  put32(r,12,generation);put32(r,16,crc32(r));return r;
}
constexpr std::optional<Entry> decode(const Record &r) {
  if(!magic(r)||r[4]!=1||r[8]>1||r[10]||r[11]||crc32(r)!=get32(r,16))return std::nullopt;
  Preferences p{r[5],r[6],static_cast<StandbyMode>(r[7]),bool(r[8]),r[9]};
  if(!valid(p))return std::nullopt;
  return Entry{p,get32(r,12)};
}
// Separately marked, nonpersistent import candidate. It cannot be decoded by
// the journal directly, and contains neither a storage generation nor a permit.
constexpr std::optional<Preferences> decode_candidate(const Record &r) {
  if(r[0]!='V'||r[1]!='I'||r[2]!='M'||r[3]!='P'||get32(r,12)!=0||
     get32(r,16)!=crc32(r))return std::nullopt;
  Record converted=r;
  converted[1]='S';converted[2]='E';converted[3]='T';
  put32(converted,16,crc32(converted));
  auto decoded=decode(converted);
  return decoded?std::optional<Preferences>{decoded->prefs}:std::nullopt;
}
enum class ReadStatus:uint8_t {Missing, Present, IoError};
struct Read {ReadStatus status;Record record{};};
enum class LoadStatus:uint8_t {Empty, Loaded, Damaged, Unsupported, IoError, Ambiguous};
struct Loaded {LoadStatus status;std::optional<Entry> entry;unsigned slot=0;};
inline Loaded resolve(const Read &a,const Read &b) {
  if(a.status==ReadStatus::IoError||b.status==ReadStatus::IoError)return {LoadStatus::IoError,{}};
  // Do not overwrite another version even when the other slot is currently valid.
  for(const auto &s:{a,b}) {
    if(s.status==ReadStatus::Present&&magic(s.record)&&s.record[4]!=1&&
       get32(s.record,16)==crc32(s.record))return {LoadStatus::Unsupported,{}};
  }
  const auto x=a.status==ReadStatus::Present?decode(a.record):std::nullopt;
  const auto y=b.status==ReadStatus::Present?decode(b.record):std::nullopt;
  if(x&&y) {
    // Successful alternating commits differ by precisely one, including wrap.
    if(uint32_t(x->generation-y->generation)==1)return {LoadStatus::Loaded,x,0};
    if(uint32_t(y->generation-x->generation)==1)return {LoadStatus::Loaded,y,1};
    return {LoadStatus::Ambiguous,{}};
  }
  if(x)return {LoadStatus::Loaded,x,0};
  if(y)return {LoadStatus::Loaded,y,1};
  return {a.status==ReadStatus::Missing&&b.status==ReadStatus::Missing?LoadStatus::Empty:LoadStatus::Damaged,{}};
}
enum class SaveStatus:uint8_t {Saved, Unchanged, Rejected, StorageError};
// Backend contract: independent slots; write only requested slot; sync must
// establish durability and read returns durable contents after sync. Actual
// ESP flash/NVS semantics and keys must be verified outside this model.
template<class Backend> Loaded load(Backend &b) {return resolve(b.read(0),b.read(1));}
template<class Backend> SaveStatus save(Backend &b,const Preferences &p) {
  if(!valid(p))return SaveStatus::Rejected;
  const auto old=load(b);
  if(old.status!=LoadStatus::Empty&&old.status!=LoadStatus::Loaded)return SaveStatus::Rejected;
  if(old.entry&&old.entry->prefs==p)return SaveStatus::Unchanged;
  const unsigned dest=old.entry?1-old.slot:0;
  auto rec=encode(p,old.entry?uint32_t(old.entry->generation+1):0u);
  if(!rec||!b.write(dest,*rec)||!b.sync())return SaveStatus::StorageError;
  const auto checked=load(b);
  if(checked.status!=LoadStatus::Loaded||checked.slot!=dest||!checked.entry||
     !(checked.entry->prefs==p)||checked.entry->generation!=get32(*rec,12))return SaveStatus::StorageError;
  return SaveStatus::Saved;
}
}
