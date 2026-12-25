#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
// Name replies for clients of our own setup hotspot only. Every IPv4 question gets
// the hotspot address; every other type (IPv6 AAAA, HTTPS) gets an immediate empty
// answer. ESPHome's built-in responder leaves those unanswered, so clients wait.
namespace esphome::venta_panel::captive_dns_b135 {
inline constexpr size_t max_packet=512;
// Check addresses that operating systems and browsers open by themselves after joining
// a hotspot. By owner decision they get a page with nothing but the address to copy on
// every platform. A name typed by hand is not listed and reaches the full page.
inline bool sign_in_window(std::string_view host,std::string_view path){
  if(const auto c=host.find(':');c!=std::string_view::npos)host=host.substr(0,c);
  for(std::string_view h:{"captive.apple.com","www.apple.com","connectivitycheck.gstatic.com","connectivitycheck.android.com",
      "clients3.google.com","www.google.com","play.googleapis.com",
      "www.msftconnecttest.com","ipv6.msftconnecttest.com","www.msftncsi.com",
      "detectportal.firefox.com","detectportal.brave-http-only.com",
      "nmcheck.gnome.org","network-test.debian.org","connectivity-check.ubuntu.com","ping.archlinux.org","fedoraproject.org",
      "spectrum.s3.amazonaws.com"})if(host==h)return true;
  for(std::string_view p:{"/generate_204","/gen_204","/hotspot-detect.html","/library/test/success.html",
      "/connecttest.txt","/ncsi.txt","/check_network_status.txt","/kindle-wifi/wifistub.html"})if(path==p)return true;
  return false;
}
// Turns the question in buf into its reply. Returns the reply length, 0 = ignore.
inline size_t reply(uint8_t *buf,size_t len,size_t cap,const uint8_t (&ip)[4]){
  if(!buf||len<17||len>cap||(buf[2]&0xf8)||buf[4]||buf[5]!=1)return 0; // standard query, one question
  size_t p=12;
  for(;;){
    if(p>=len)return 0;
    const uint8_t n=buf[p];
    if(n==0){++p;break;}
    if(n>63||p+1u+n>=len||p-12u>253u)return 0;
    p+=1u+n;
  }
  if(p+4>len)return 0;
  const bool in=buf[p+2]==0&&buf[p+3]==1,a=in&&buf[p]==0&&buf[p+1]==1;
  p+=4;
  if(a&&p+16>cap)return 0;
  buf[2]=uint8_t(0x84|(buf[2]&1));buf[3]=0; // authoritative reply, no error
  buf[6]=0;buf[7]=a?1:0;std::memset(buf+8,0,4);
  if(a){
    const uint8_t rr[12]={0xc0,12,0,1,0,1,0,0,0,10,0,4};
    std::memcpy(buf+p,rr,12);std::memcpy(buf+p+12,ip,4);p+=16;
  }
  return p;
}
}
