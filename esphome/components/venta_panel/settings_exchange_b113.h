#pragma once
#include "entity_bridge_b108.h"
#include <array>
#include <string>
#include <string_view>

namespace esphome::venta_panel::settings_b113 {
// External storage token: user preferences only, no live mode, warnings,
// passwords, GPIO telemetry, owner identity or operational authorization.
using Mode=integrated_b107::Mode;
struct Preferences {uint8_t stage,target,brightness;Mode remembered;bool dim;};
using Record=std::array<uint8_t,16>;
inline bool valid(Preferences p){
  return p.stage>=1&&p.stage<=3&&p.target>=30&&p.target<=70&&p.brightness<=10&&
    (p.remembered==Mode::Manual||p.remembered==Mode::Automatic||p.remembered==Mode::Sleep);
}
inline uint32_t crc(Record const&r){
  uint32_t c=0xffffffffu;
  for(unsigned i=0;i<12;++i){c^=r[i];for(unsigned j=0;j<8;++j)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}
  return ~c;
}
inline std::string encode(Preferences p){
  if(!valid(p))return {};
  Record r{'V','S','B',1,1,p.stage,p.target,uint8_t(p.remembered),p.brightness,uint8_t(p.dim),0,0};
  auto c=crc(r);for(unsigned i=0;i<4;++i)r[12+i]=uint8_t(c>>(8*i));
  std::string out;out.reserve(32);constexpr char hex[]="0123456789abcdef";
  for(auto b:r){out+=hex[b>>4];out+=hex[b&15];}return out;
}
inline std::optional<Preferences> decode(std::string_view s){
  if(s.size()!=32)return {};
  Record r{};auto nib=[](char x)->int{return x>='0'&&x<='9'?x-'0':x>='a'&&x<='f'?x-'a'+10:-1;};
  for(unsigned i=0;i<16;++i){int a=nib(s[2*i]),b=nib(s[2*i+1]);if(a<0||b<0)return {};r[i]=uint8_t(a*16+b);}
  if(r[0]!='V'||r[1]!='S'||r[2]!='B'||r[3]!=1||r[4]!=1||r[9]>1||r[10]||r[11])return {};
  uint32_t c=0;for(unsigned i=0;i<4;++i)c|=uint32_t(r[12+i])<<(8*i);
  if(c!=crc(r))return {};
  Preferences p{r[5],r[6],r[8],Mode(r[7]),bool(r[9])};
  return valid(p)?std::optional<Preferences>{p}:std::nullopt;
}
inline std::string export_token(const entity_b108::Bridge &bridge){
  const auto &v=bridge.state().view;
  if(v.model!=integrated_b107::Model::Confirmed||v.settings.edit!=touch_model::Edit::None)return {};
  auto remembered=v.settings.mode==Mode::Off?v.settings.standby_mode:v.settings.mode;
  return encode({uint8_t(v.settings.stage),uint8_t(v.settings.target),uint8_t(v.settings.brightness),remembered,v.auto_dim});
}
inline bool import_token(entity_b108::Bridge &bridge,std::string_view token,uint32_t now){
  auto p=decode(token);
  return p&&bridge.restore_standby(p->stage,p->target,p->remembered,p->brightness,p->dim,now);
}
}
