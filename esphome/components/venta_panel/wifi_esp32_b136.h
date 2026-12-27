#pragma once
#include "wifi_control_b135.h"
#include "client_info_b136.h"
#include "wifi_import_esp32_b136.h"
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <lwip/etharp.h>
#include "address_b138.h"
#include "esphome/core/helpers.h"
#include <vector>
#include <cstring>
#include <esp_wifi.h>
#include "esphome/components/wifi/wifi_component.h"

namespace esphome::venta_panel::wifi_b136 {
inline address_b138::Rival rival; // main loop only
// Fixed address for the current home network. The router has always been asked before.
class AddressPort {
 public:
  AddressPort(esphome::wifi::WiFiComponent *w,const std::string &network,bool busy):w_(w),network_(network),busy_(busy){}
  address_b138::Plan current(){
    address_b138::Plan p;char b[esphome::wifi::SSID_BUFFER_SIZE];const char *name=nullptr;
    if(busy_||network_.empty()||!w_->is_connected()||!(name=w_->wifi_ssid_to(b))||network_!=name)return p;
    esp_netif_ip_info_t i{};auto *n=sta();
    if(n&&esp_netif_get_ip_info(n,&i)==ESP_OK){p.ip=ntohl(i.ip.addr);p.mask=ntohl(i.netmask.addr);p.gateway=ntohl(i.gw.addr);}
    return p;
  }
  void probe(uint32_t ip){esphome::LwIPLock lock;if(auto *n=raw()){ip4_addr_t a{htonl(ip)};etharp_request(n,&a);}}
  bool answered(uint32_t ip){
    esphome::LwIPLock lock;auto *n=raw();if(!n)return false;
    ip4_addr_t a{htonl(ip)};eth_addr *mac=nullptr;const ip4_addr_t *found=nullptr;
    if(etharp_find_addr(n,&a,&mac,&found)<0||!mac||!address_b138::stranger(mac->addr,n->hwaddr))return false;
    rival.ip=ip;std::memcpy(rival.mac.data(),mac->addr,6);return true;
  }
  bool apply(const address_b138::Plan &p){
    auto *n=sta();if(!n)return false;
    const auto stopped=esp_netif_dhcpc_stop(n);
    if(stopped!=ESP_OK&&stopped!=ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED)return false;
    esp_netif_ip_info_t i{};i.ip.addr=htonl(p.ip);i.netmask.addr=htonl(p.mask);i.gw.addr=htonl(p.gateway);
    if(esp_netif_set_ip_info(n,&i)!=ESP_OK){router();return false;}
    esp_netif_dns_info_t d{};d.ip.type=ESP_IPADDR_TYPE_V4;d.ip.u_addr.ip4.addr=htonl(p.dns);esp_netif_set_dns_info(n,ESP_NETIF_DNS_MAIN,&d);
    return true;
  }
  void router(){if(auto *n=sta())esp_netif_dhcpc_start(n);}
 private:
  static esp_netif_t *sta(){return esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");}
  static netif *raw(){auto *n=sta();return n?static_cast<netif *>(esp_netif_get_netif_impl(n)):nullptr;}
  esphome::wifi::WiFiComponent *w_;const std::string &network_;bool busy_;
};
// Single configured station in this compile profile. Never call save_wifi_sta
// or modify any NVS, credentials or application partitions.
class Port {
 public:
  explicit Port(esphome::wifi::WiFiComponent *w):w_(w){}
  bool disabled(){return w_->is_disabled();}
  bool ap_active(){return w_->is_ap_active();}
  bool ap_client(){
    wifi_sta_list_t l{};
    return ap_active()&&esp_wifi_ap_get_sta_list(&l)==ESP_OK&&l.num>0;
  }
  // RAM only; used from the next hotspot start.
  // Joined devices. IP and MAC only while the hotspot is on; nothing is stored.
  std::vector<client_b136::Client> clients(uint32_t now){
    std::vector<client_b136::Client> out;
    wifi_sta_list_t l{};
    if(!ap_active()||esp_wifi_ap_get_sta_list(&l)!=ESP_OK||l.num<=0){seen_.clear();return out;}
    std::vector<esp_netif_pair_mac_ip_t> pairs(size_t(l.num));
    for(int i=0;i<l.num;++i)std::memcpy(pairs[size_t(i)].mac,l.sta[i].mac,6);
    auto *ap=esp_netif_get_handle_from_ifkey("WIFI_AP_DEF");
    const bool ips=ap&&esp_netif_dhcps_get_clients_by_mac(ap,l.num,pairs.data())==ESP_OK;
    std::vector<Seen> keep;
    for(int i=0;i<l.num;++i){
      const auto &x=l.sta[i];client_b136::Client c;std::memcpy(c.mac.data(),x.mac,6);
      c.rssi=x.rssi;c.phy=x.phy_11n?3:x.phy_11g?2:x.phy_11b?1:0;c.ip=ips?ntohl(pairs[size_t(i)].ip.addr):0;
      Seen s{c.mac,now};for(const auto &o:seen_)if(o.mac==c.mac)s.at=o.at;
      keep.push_back(s);c.since=(now-s.at)/1000;out.push_back(c);
    }
    seen_.swap(keep);return out;
  }
  // Facts about the current connection for the page. The name is foreign text: escaped there.
  struct Link {bool valid=false;std::string ssid;int rssi=0;unsigned channel=0,phy=0,auth=0;uint32_t ip=0,gateway=0,dns=0,mask=0;std::array<uint8_t,6> bssid{},mac{};};
  Link link(){
    Link k;const bool ap=ap_active()&&!w_->is_connected();
    esp_wifi_get_mac(ap?WIFI_IF_AP:WIFI_IF_STA,k.mac.data());
    auto *n=esp_netif_get_handle_from_ifkey(ap?"WIFI_AP_DEF":"WIFI_STA_DEF");
    esp_netif_ip_info_t i{};if(n&&esp_netif_get_ip_info(n,&i)==ESP_OK){k.ip=ntohl(i.ip.addr);k.gateway=ntohl(i.gw.addr);k.mask=ntohl(i.netmask.addr);}
    if(ap){k.valid=true;k.ssid=std::string(w_->get_ap().get_ssid().c_str());return k;}
    wifi_ap_record_t r{};if(!w_->is_connected()||esp_wifi_sta_get_ap_info(&r)!=ESP_OK)return k;
    esp_netif_dns_info_t d{};if(n&&esp_netif_get_dns_info(n,ESP_NETIF_DNS_MAIN,&d)==ESP_OK)k.dns=ntohl(d.ip.u_addr.ip4.addr);
    k.valid=true;k.ssid=reinterpret_cast<const char *>(r.ssid);k.rssi=r.rssi;k.channel=r.primary;k.auth=unsigned(r.authmode);
    k.phy=r.phy_11n?3:r.phy_11g?2:r.phy_11b?1:0;std::memcpy(k.bssid.data(),r.bssid,6);return k;
  }
  // Network this firmware would use again when the hotspot ends.
  std::string known_network(){return saved_?std::string(saved_->get_ssid().c_str()):w_->has_sta()?std::string(w_->get_sta().get_ssid().c_str()):std::string();}
  void ap_password(const char *p){if(!w_->has_ap())return;auto ap=w_->get_ap();ap.set_password(p);w_->set_ap(ap);}
  void enable(){w_->enable();}
  void disable(){w_->disable();}
  bool enter_ap_only(){
    if(!w_->has_ap()||!w_->has_sta()||saved_)return false;
    auto sta=w_->get_sta();
    // Selected network must exist; refuse rather than lose unknown configuration.
    if(sta.get_ssid().length()==0)return false;
    saved_=sta;w_->disable();w_->clear_sta();w_->enable();
    return true;
  }
  bool restore_station(){
    if(!saved_)return false;
    w_->disable();w_->set_sta(*saved_);saved_.reset();w_->enable();return true;
  }
  // B136: also from the home network. begin_trial() keeps the current network for the way back.
  bool provisioning_available(){return ap_active()||w_->is_connected();}
  bool begin_trial(const char *ssid,const char *password){
    if(!provisioning_available())return false;
    prior_ap_only_=false;
    if(!saved_){
      if(!w_->has_sta())prior_ap_only_=true;
      else {
        auto sta=w_->get_sta();
        if(sta.get_ssid().length()==0)return false;
        saved_=sta;
      }
    }
    esphome::wifi::WiFiAP candidate{};
    candidate.set_ssid(ssid);candidate.set_password(password);
    wifi_b135::control().handover_to_provisioning();
    w_->disable();w_->set_sta(candidate);w_->enable();
    return true;
  }
  bool connected_to(const char *ssid){
    if(!w_->is_connected())return false;
    char actual[esphome::wifi::SSID_BUFFER_SIZE];
    const char *name=w_->wifi_ssid_to(actual);
    return name&&std::strcmp(name,ssid)==0;
  }
  // Hotspot only from now on.
  void forget_station(){saved_.reset();prior_ap_only_=false;w_->disable();w_->clear_sta();w_->enable();}
  void finish_trial(){saved_.reset();prior_ap_only_=false;}
  bool rollback_trial(){
    if(prior_ap_only_){prior_ap_only_=false;w_->disable();w_->clear_sta();w_->enable();return true;}
    return restore_station();
  }
 private:
  struct Seen {std::array<uint8_t,6> mac;uint32_t at;};
  std::vector<Seen> seen_;
  esphome::wifi::WiFiComponent *w_;
  std::optional<esphome::wifi::WiFiAP> saved_;
  bool prior_ap_only_=false;
};
}
