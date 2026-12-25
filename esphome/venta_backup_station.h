#pragma once
#include "venta_backup_localnet.h"
#include <esp_netif.h>
#include <esp_http_server.h>
#include <lwip/sockets.h>
namespace venta_backup {
inline bool ipv4_address(const sockaddr_storage &addr,uint32_t &value) {
  if(addr.ss_family==AF_INET) {
    auto *v4=reinterpret_cast<const sockaddr_in*>(&addr);
    value=ntohl(v4->sin_addr.s_addr);return true;
  }
#if LWIP_IPV6
  if(addr.ss_family==AF_INET6) {
    auto *v6=reinterpret_cast<const sockaddr_in6*>(&addr);
    auto *p=reinterpret_cast<const uint8_t*>(&v6->sin6_addr);
    for(unsigned i=0;i<10;i++)if(p[i]!=0)return false;
    if(p[10]!=255||p[11]!=255)return false;
    value=(uint32_t(p[12])<<24)|(uint32_t(p[13])<<16)|(uint32_t(p[14])<<8)|p[15];return true;
  }
#endif
  return false;
}
inline bool station_peer_allowed(httpd_req_t *req) {
  auto *station=esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
  esp_netif_ip_info_t info{};
  if(!station||!esp_netif_is_netif_up(station)||esp_netif_get_ip_info(station,&info)!=ESP_OK)return false;
  int fd=httpd_req_to_sockfd(req);
  if(fd<0)return false;
  sockaddr_storage local{},peer{};
  socklen_t local_len=sizeof(local),peer_len=sizeof(peer);
  if(getsockname(fd,reinterpret_cast<sockaddr*>(&local),&local_len)!=0||
     getpeername(fd,reinterpret_cast<sockaddr*>(&peer),&peer_len)!=0)return false;
  uint32_t local_ip=0,peer_ip=0;
  return ipv4_address(local,local_ip)&&ipv4_address(peer,peer_ip)&&
    local_ipv4_peer(ntohl(info.ip.addr),ntohl(info.netmask.addr),local_ip,peer_ip);
}
}
