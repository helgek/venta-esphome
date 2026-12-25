#pragma once
#include "captive_dns_b135.h"
#include <fcntl.h>
#include <lwip/sockets.h>
namespace esphome::venta_panel::captive_dns_b135 {
// Main loop only. Bound to the hotspot address, so it never serves the home network.
class Server {
 public:
  uint32_t answered()const{return answered_;}
  void tick(bool ap){
    if(!ap){stop();return;}
    if(fd_<0&&!start())return;
    for(int i=0;i<8;++i){
      sockaddr_in from{};socklen_t n=sizeof(from);
      const int len=::recvfrom(fd_,buf_,sizeof(buf_),MSG_DONTWAIT,reinterpret_cast<sockaddr*>(&from),&n);
      if(len<=0)return;
      const size_t out=reply(buf_,size_t(len),sizeof(buf_),address);
      if(out&&::sendto(fd_,buf_,out,MSG_DONTWAIT,reinterpret_cast<sockaddr*>(&from),n)==int(out))++answered_;
    }
  }
 private:
  static constexpr uint8_t address[4]={4,3,2,1}; // wifi_setup_b115::setup_address
  bool start(){
    if(wait_){--wait_;return false;}
    wait_=50; // retry about once a second
    const int fd=::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);if(fd<0)return false;
    sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(53);a.sin_addr.s_addr=htonl(0x04030201u);
    if(::bind(fd,reinterpret_cast<sockaddr*>(&a),sizeof(a))!=0){::close(fd);return false;}
    fd_=fd;return true;
  }
  void stop(){if(fd_>=0){::close(fd_);fd_=-1;}wait_=0;}
  int fd_=-1;unsigned wait_=0;uint32_t answered_=0;uint8_t buf_[max_packet]{};
};
inline Server& server(){static Server s;return s;}
}
