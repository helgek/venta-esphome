#pragma once
#include "store_b138.h"
#include "esphome/core/defines.h"
#include "esphome/core/preferences.h"
#ifdef USE_API_NOISE
#include "esphome/components/api/api_server.h"
#endif
// Key of the encrypted connection to Home Assistant, kept with the other settings of this firmware.
// ESPHome asks for its preference; tools/b138/keep_api_key.py leads that request here instead of to NVS.
// Builds without that step (the owner build has a fixed key) have no such pointer: weak, address zero.
namespace esphome::esp32 {extern __attribute__((weak)) bool (*venta_keep_preference)(uint32_t key,const uint8_t *data,size_t len);}
namespace venta_b138 {
inline constexpr uint32_t api_key_preference=88491486u; // NOISE_PSK_PREF_HASH of the API component
#if defined(USE_API_NOISE)&&!defined(USE_API_NOISE_PSK_FROM_YAML)
inline constexpr bool api_key_exchange=true;
static_assert(sizeof(esphome::api::SavedNoisePsk)==api_key_size);
inline bool api_key_forget(){return esphome::api::global_api_server&&esphome::api::global_api_server->clear_noise_psk(true);}
#else
inline constexpr bool api_key_exchange=false;
inline bool api_key_forget(){return false;}
#endif
// Before the API starts: the stored key waits where ESPHome looks first.
inline void api_key_offer(const ApiKey &key,bool (*keep)(uint32_t,const uint8_t*,size_t)){
  if(!api_key_exchange||!&esphome::esp32::venta_keep_preference)return;
  esphome::esp32::venta_keep_preference=keep;
  if(key!=ApiKey{})esphome::global_preferences->make_preference(key.size(),api_key_preference,true).save(key.data(),key.size());
}
}
