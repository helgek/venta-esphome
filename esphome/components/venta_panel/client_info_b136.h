#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
// Names a hotspot client from what its browser or connection check sends. Every output
// is a fixed word or digits and dots, so nothing from outside reaches the page unchecked.
namespace esphome::venta_panel::client_b136 {
struct Info {std::string type,os,browser;};
inline std::string version(std::string_view ua,std::string_view after,unsigned parts){
  auto p=ua.find(after);if(p==std::string_view::npos)return {};
  p+=after.size();std::string out;unsigned dots=0;
  while(p<ua.size()&&out.size()<8){
    const char c=ua[p]=='_'?'.':ua[p];
    if(c=='.'){if(++dots>=parts)break;}else if(c<'0'||c>'9')break;
    out+=c;++p;
  }
  while(!out.empty()&&out.back()=='.')out.pop_back();
  return out;
}
inline std::string with(std::string_view name,const std::string &v){return v.empty()?std::string(name):std::string(name)+" "+v;}
inline Info parse(std::string_view ua){
  auto has=[&](std::string_view x){return ua.find(x)!=std::string_view::npos;};
  Info i;
  if(has("iPhone")){i.type="iPhone";i.os=with("iOS",version(ua,"iPhone OS ",2));}
  else if(has("iPad")){i.type="iPad";i.os=with("iPadOS",version(ua,"CPU OS ",2));}
  else if(has("Android")){i.type="Android";const auto v=version(ua,"Android ",1);i.os=has("Android 10; K")?"Android":with("Android",v);}
  else if(has("Macintosh")){i.type="Mac";i.os="macOS";}
  else if(has("Windows")){i.type="Windows";i.os="Windows";}
  else if(has("CrOS")){i.type="Chromebook";i.os="ChromeOS";}
  else if(has("Linux")){i.type="Linux";i.os="Linux";}
  if(has("CaptiveNetworkSupport"))return i; // the system's own connection check
  if(has("Edg"))i.browser=with("Edge",version(ua,has("EdgA/")?"EdgA/":has("EdgiOS/")?"EdgiOS/":"Edg/",1));
  else if(has("SamsungBrowser/"))i.browser=with("Samsung Internet",version(ua,"SamsungBrowser/",1));
  else if(has("OPR/"))i.browser=with("Opera",version(ua,"OPR/",1));
  else if(has("Firefox/")||has("FxiOS/"))i.browser=with("Firefox",version(ua,has("FxiOS/")?"FxiOS/":"Firefox/",1));
  else if(has("CriOS/"))i.browser=with("Chrome",version(ua,"CriOS/",1));
  else if(has("Chrome/"))i.browser=with("Chrome",version(ua,"Chrome/",1));
  else if(has("Safari/")&&has("Version/"))i.browser=with("Safari",version(ua,"Version/",1));
  return i;
}
// Used only when the browser has not been seen: the address the system checks by itself.
inline const char *type_from_check(std::string_view host,std::string_view path){
  if(host=="captive.apple.com"||path=="/hotspot-detect.html"||path=="/library/test/success.html")return "Apple";
  if(path=="/generate_204"||path=="/gen_204")return "Android";
  if(host=="www.msftconnecttest.com"||path=="/connecttest.txt"||path=="/ncsi.txt")return "Windows";
  return "";
}
// Remembers the last few clients by hotspot address.
class Memory {
 public:
  void note(uint32_t ip,std::string_view ua,std::string_view host,std::string_view path){
    if((ip&0xffffff00u)!=0x04030200u)return;
    auto &s=slot(ip);auto i=parse(ua);
    if(i.type.empty())i.type=type_from_check(host,path);
    if(!i.type.empty()&&(s.info.type.empty()||s.info.type=="Apple"||i.type!="Apple"))s.info.type=i.type;
    if(!i.os.empty())s.info.os=i.os;
    if(!i.browser.empty())s.info.browser=i.browser;
  }
  Info find(uint32_t ip)const{for(const auto &s:slots_)if(s.ip==ip&&ip)return s.info;return {};}
  void forget(uint32_t ip){for(auto &s:slots_)if(s.ip==ip)s=Slot{};}
 private:
  struct Slot {uint32_t ip=0,used=0;Info info;};
  Slot &slot(uint32_t ip){
    Slot *old=&slots_[0];
    for(auto &s:slots_){if(s.ip==ip){s.used=++clock_;return s;}if(s.used<old->used)old=&s;}
    *old=Slot{};old->ip=ip;old->used=++clock_;return *old;
  }
  std::array<Slot,8> slots_;uint32_t clock_=0;
};
// Text from outside (network names) as a JSON string body: valid UTF-8 kept, rest replaced.
inline std::string escape(std::string_view s){
  std::string o;
  for(size_t i=0;i<s.size();){
    const uint8_t c=uint8_t(s[i]);size_t n=c<0x80?1:c>=0xc2&&c<0xe0?2:c>=0xe0&&c<0xf0?3:c>=0xf0&&c<0xf5?4:0;
    bool ok=n&&i+n<=s.size();for(size_t k=1;ok&&k<n;++k)ok=(uint8_t(s[i+k])&0xc0)==0x80;
    if(!ok||c<32||c==127){o+='?';++i;continue;}
    if(c=='"'||c=='\\')o+='\\';
    o.append(s.substr(i,n));i+=n;
  }
  return o;
}
inline std::string dotted(uint32_t a){char b[16];std::snprintf(b,sizeof(b),"%u.%u.%u.%u",unsigned(a>>24),unsigned((a>>16)&255),unsigned((a>>8)&255),unsigned(a&255));return a?b:"";}
inline std::string mac_text(const std::array<uint8_t,6> &m){char b[18];std::snprintf(b,sizeof(b),"%02X:%02X:%02X:%02X:%02X:%02X",m[0],m[1],m[2],m[3],m[4],m[5]);return b;}
// Which segments were lit at any time and which all the time during the last moments:
// the difference is what blinks.
class Lit {
 public:
  using Bytes=std::array<uint8_t,5>;
  void add(const Bytes &p,uint32_t now){
    if(!started_||uint32_t(now-at_)>=600){old_any_=started_?any_:p;old_all_=started_?all_:p;any_=all_=p;at_=now;started_=true;}
    for(size_t i=0;i<5;++i){any_[i]|=p[i];all_[i]&=p[i];}
  }
  std::string any()const{Bytes b;for(size_t i=0;i<5;++i)b[i]=any_[i]|old_any_[i];return hex(b);}
  std::string all()const{Bytes b;for(size_t i=0;i<5;++i)b[i]=all_[i]&old_all_[i];return hex(b);}
 private:
  static std::string hex(const Bytes &b){std::string o;constexpr char h[]="0123456789ABCDEF";for(auto x:b){o+=h[x>>4];o+=h[x&15];}return o;}
  Bytes any_{},all_{},old_any_{},old_all_{};uint32_t at_=0;bool started_=false;
};
struct Client {uint32_t ip=0;std::array<uint8_t,6> mac{};int rssi=0;uint8_t phy=0;uint32_t since=0;}; // phy: 1 b, 2 g, 3 n
inline std::string json(const Client &c,const Info &i,uint32_t self){
  static constexpr const char *phy[]={"–","802.11b (Wi-Fi 1)","802.11g (Wi-Fi 3)","802.11n (Wi-Fi 4)"};
  char b[200];
  std::string o="{\"type\":\""+i.type+"\",\"os\":\""+i.os+"\",\"browser\":\""+i.browser+"\",\"ip\":\"";
  if(c.ip){std::snprintf(b,sizeof(b),"%u.%u.%u.%u",unsigned(c.ip>>24),unsigned((c.ip>>16)&255),unsigned((c.ip>>8)&255),unsigned(c.ip&255));o+=b;}
  std::snprintf(b,sizeof(b),"\",\"mac\":\"%02X:%02X:%02X:%02X:%02X:%02X\",\"rssi\":%d,\"phy\":\"%s\",\"since\":%lu,\"self\":%s}",
    c.mac[0],c.mac[1],c.mac[2],c.mac[3],c.mac[4],c.mac[5],c.rssi,phy[c.phy>3?0:c.phy],(unsigned long)c.since,c.ip&&c.ip==self?"true":"false");
  return o+b;
}
}
