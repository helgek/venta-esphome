#pragma once
#include <array>
#include "esphome/core/preferences.h"
namespace esphome::esp32{extern bool (*venta_keep_preference)(uint32_t,const uint8_t*,size_t);}
namespace esphome::api{struct SavedNoisePsk{std::array<uint8_t,32> psk;};
struct APIServer{bool set(uint8_t v){SavedNoisePsk s;s.psk.fill(v);sim_queue[88491486u].assign(s.psk.begin(),s.psk.end());return esp32::venta_keep_preference&&esp32::venta_keep_preference(88491486u,s.psk.data(),32);}bool clear_noise_psk(bool){return set(0);}
  int loaded(){auto i=sim_queue.find(88491486u);return i==sim_queue.end()?0:i->second[0];}};
inline APIServer sim_api;inline APIServer*global_api_server=&sim_api;}
