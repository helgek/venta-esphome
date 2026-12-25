#pragma once
#include "boot_b136.h"
#include "gpio_trace_b127.h"
#include <driver/gpio.h>
namespace venta_b127 {
inline Capture capture;
// Same input-only pin configuration as live B101; no extra flash operation.
// Internal pull-ups bias five pins weakly, as in B101. GPIO35 has no pull.
inline bool cached_qualified(){
  return venta_b136::hardware_allowed();
}
inline bool configure_inputs(){
  gpio_config_t c{};
  c.pin_bit_mask=(1ULL<<13)|(1ULL<<17)|(1ULL<<18)|(1ULL<<19)|(1ULL<<23);
  c.mode=GPIO_MODE_INPUT;
  c.pull_up_en=GPIO_PULLUP_ENABLE;
  c.pull_down_en=GPIO_PULLDOWN_DISABLE;
  c.intr_type=GPIO_INTR_DISABLE;
  if(gpio_config(&c)!=ESP_OK)return false;
  c.pin_bit_mask=1ULL<<35;
  c.pull_up_en=GPIO_PULLUP_DISABLE;
  return gpio_config(&c)==ESP_OK;
}
inline uint8_t read_mask(){
  constexpr gpio_num_t pins[]={GPIO_NUM_23,GPIO_NUM_19,GPIO_NUM_18,GPIO_NUM_17,GPIO_NUM_13,GPIO_NUM_35};
  uint8_t mask=0;
  for(unsigned i=0;i<6;++i)if(gpio_get_level(pins[i])==0)mask|=uint8_t(1u<<i);
  return mask;
}
inline std::optional<uint8_t> read_matching(){
  const auto a=read_mask();
  const auto b=read_mask();
  if(a!=b)return std::nullopt;
  return a;
}
inline void init(){
  // B125 already selected and verified App0 before this late setup.
  capture.init(venta_b125::now(),cached_qualified(),configure_inputs);
}
inline void tick(){
  capture.tick(venta_b125::now(),cached_qualified(),read_matching);
}
inline std::string snapshot(){
  // Refuse to publish a stale active trace if the recovery guard just failed.
  if(capture.trace.active&&!cached_qualified())capture.trace.stop("guard_lost");
  return capture.snapshot(venta_b125::now());
}
}
