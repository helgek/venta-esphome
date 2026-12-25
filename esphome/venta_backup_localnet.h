#pragma once
#include <cstdint>
namespace venta_backup {
// IPv4 in host byte order. Restrict to a private, directly attached subnet.
// Reject invalid masks, network/broadcast, own IP and public addresses.
inline bool private_ipv4(uint32_t ip) {
  return (ip&0xff000000u)==0x0a000000u ||
         (ip&0xfff00000u)==0xac100000u ||
         (ip&0xffff0000u)==0xc0a80000u;
}
inline bool local_ipv4_peer(uint32_t station,uint32_t mask,uint32_t local,uint32_t peer) {
  if(!mask||mask>=0xfffffffeu||!private_ipv4(station)||!private_ipv4(peer)||local!=station||peer==station)return false;
  const uint32_t minimum=(station&0xff000000u)==0x0a000000u?0xff000000u:
    ((station&0xfff00000u)==0xac100000u?0xfff00000u:0xffff0000u);
  if((mask&minimum)!=minimum)return false;
  auto host_mask=~mask;
  if((host_mask&(host_mask+1u))!=0u)return false;
  auto network=station&mask;
  return (peer&mask)==network && (peer&host_mask)!=0 && (peer&host_mask)!=host_mask &&
    (station&host_mask)!=0 && (station&host_mask)!=host_mask;
}
}
