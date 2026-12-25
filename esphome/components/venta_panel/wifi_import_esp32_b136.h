#pragma once
#include "wifi_import_b136.h"
#include <esp_partition.h>
#include <string>
#include "esphome/components/wifi/wifi_component.h"

namespace esphome::venta_panel::wifi_import_b136 {
inline Outcome &last(){static Outcome o=Outcome::NotRun;return o;}
// Name only, for the page after login. The password is read again when it is used.
inline std::string &saved_name(){static std::string n;return n;}
inline Outcome read(Credentials &c){
  const auto *p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_NVS,"nvs");
  if(!p||p->encrypted)return Outcome::Unreadable;
  auto from=[p](uint32_t at,uint8_t *out,size_t n){return esp_partition_read(p,at,out,n)==ESP_OK;};
  return import(from,p->size,c);
}
// Only the name, so that the page can offer this network. Nothing is used without the owner's choice.
inline Outcome look(){Credentials c;last()=read(c);saved_name()=last()==Outcome::Imported?c.ssid.data():"";return last();}
// Takes the network over for this start. RAM only, never save_wifi_sta.
inline Outcome apply(esphome::wifi::WiFiComponent *w){
  Credentials c;last()=read(c);
  if(last()==Outcome::Imported){
    saved_name()=c.ssid.data();
    esphome::wifi::WiFiAP sta{};
    sta.set_ssid(c.ssid.data());sta.set_password(c.password.data());
    w->set_sta(sta);
  }
  return last();
}
}
