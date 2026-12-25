#pragma once
#include "settings_exchange_b113.h"
// B136 settings code: byte 10 stores the Sleep display choice plus one. Codes from
// older versions (byte 10 = 0) are accepted; there one switch covered both cases.
// B137: byte 11 = minutes between restart tries (1 to 60), top bit = switched on; 0 = defaults.
// B138: bit 6 of byte 11 = display black while running.
namespace esphome::venta_panel::settings_b136 {
using integrated_b107::SleepDisplay;
struct Preferences {settings_b113::Preferences base;SleepDisplay sleep;bool restart=false;unsigned minutes=5;bool running_black=false;};
inline std::string hex(const settings_b113::Record &r){
  std::string out;out.reserve(32);constexpr char h[]="0123456789abcdef";
  for(auto b:r){out+=h[b>>4];out+=h[b&15];}return out;
}
inline void seal(settings_b113::Record &r){auto c=settings_b113::crc(r);for(unsigned i=0;i<4;++i)r[12+i]=uint8_t(c>>(8*i));}
inline std::string encode(const Preferences &p){
  if(!settings_b113::valid(p.base)||uint8_t(p.sleep)>2||p.minutes<1||p.minutes>60)return {};
  settings_b113::Record r{'V','S','B',1,1,p.base.stage,p.base.target,uint8_t(p.base.remembered),p.base.brightness,uint8_t(p.base.dim),uint8_t(unsigned(p.sleep)+1u),uint8_t(!p.restart&&!p.running_black&&p.minutes==5?0u:p.minutes|(p.restart?128u:0u)|(p.running_black?64u:0u))};
  seal(r);return hex(r);
}
inline std::optional<Preferences> decode(std::string_view s){
  if(const auto old=settings_b113::decode(s))return Preferences{*old,old->dim?SleepDisplay::Black:SleepDisplay::Bright};
  if(s.size()!=32||s[20]!='0'||s[21]<'1'||s[21]>'3')return {};
  settings_b113::Record r{};auto nib=[](char x)->int{return x>='0'&&x<='9'?x-'0':x>='a'&&x<='f'?x-'a'+10:-1;};
  for(unsigned i=0;i<16;++i){const int a=nib(s[2*i]),b=nib(s[2*i+1]);if(a<0||b<0)return {};r[i]=uint8_t(a*16+b);}
  uint32_t c=0;for(unsigned i=0;i<4;++i)c|=uint32_t(r[12+i])<<(8*i);
  if(c!=settings_b113::crc(r))return {};
  const auto sleep=SleepDisplay(r[10]-1u);const unsigned m=r[11]&63u;const bool on=r[11]&128u,black=r[11]&64u;
  if(r[11]&&(m<1||m>60))return {};
  r[10]=r[11]=0;seal(r); // the older checks cover everything else
  const auto base=settings_b113::decode(hex(r));
  return base?std::optional<Preferences>{Preferences{*base,sleep,on,m?m:5,black}}:std::nullopt;
}
inline std::string export_token(const entity_b108::Bridge &bridge){
  const auto &v=bridge.state().view;const auto old=settings_b113::decode(settings_b113::export_token(bridge));
  return old&&v.sleep_display?encode({*old,*v.sleep_display,v.auto_restart,v.restart_minutes,v.running_black}):std::string();
}
inline bool import_token(entity_b108::Bridge &bridge,std::string_view token,uint32_t now){
  const auto p=decode(token);
  return p&&bridge.restore_standby(p->base.stage,p->base.target,p->base.remembered,p->base.brightness,p->base.dim,now)&&
    bridge.sleep_display(float(uint8_t(p->sleep)),now)&&bridge.auto_restart(p->restart,now)&&bridge.restart_minutes(float(p->minutes),now)&&bridge.running_black(p->running_black,now);
}
}
