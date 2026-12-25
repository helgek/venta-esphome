#pragma once
#include "venta_backup_station.h"
#include "wifi_setup_b115.h"
namespace venta_b131_setup {
inline bool ap_peer(httpd_req_t* r) {
  auto *ap=esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
  esp_netif_ip_info_t info{};
  if(!ap||!esp_netif_is_netif_up(ap)||esp_netif_get_ip_info(ap,&info)!=ESP_OK||ntohl(info.ip.addr)!=esphome::venta_panel::wifi_setup_b115::setup_address)return false;
  const int fd=httpd_req_to_sockfd(r);if(fd<0)return false;
  sockaddr_storage l{},p{};socklen_t a=sizeof(l),b=sizeof(p);
  uint32_t local=0,peer=0;
  return getsockname(fd,reinterpret_cast<sockaddr*>(&l),&a)==0&&getpeername(fd,reinterpret_cast<sockaddr*>(&p),&b)==0&&
    venta_backup::ipv4_address(l,local)&&venta_backup::ipv4_address(p,peer)&&esphome::venta_panel::wifi_setup_b115::setup_socket(local,peer);
}
inline bool local_peer(httpd_req_t* r){return ap_peer(r)||venta_backup::station_peer_allowed(r);}
}
