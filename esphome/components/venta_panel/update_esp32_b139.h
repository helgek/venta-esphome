#pragma once
#include <cstddef>
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
// Connection to the OTA backend of ESPHome. venta_guard (public) or tools/b139/guard_updates.py adds the two
// pointers to it; as long as nobody connects them, every update is refused. Builds without the function
// have no such pointers: weak, address zero.
namespace esphome::ota {
extern __attribute__((weak)) bool (*venta_update_begin)(size_t size);
extern __attribute__((weak)) void (*venta_update_failed)();
}
namespace venta_b139 {
inline bool built(){return &esphome::ota::venta_update_begin!=nullptr&&&esphome::ota::venta_update_failed!=nullptr;}
inline void connect(bool (*begin)(size_t),void (*failed)()){
  if(!built())return;
  esphome::ota::venta_update_begin=begin;esphome::ota::venta_update_failed=failed;
}
inline void wait(uint32_t ms){esphome::App.feed_wdt();esphome::delay(ms);}
}
