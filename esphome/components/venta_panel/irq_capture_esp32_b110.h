#pragma once
#include "irq_window_b110.h"
#include <driver/gpio.h>
#include <esp_attr.h>
#include <esp_intr_alloc.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

namespace esphome::venta_panel::irq_b110 {
// GPIO34: input-only, no pull or output; original firmware registers edge 1.
// No access to I2C, motor GPIO, boot partitions or other pin numbers.
class Capture {
 public:
  bool begin(){
    if(attempted_)return ready_;
    attempted_=true;
    // Do not assume ownership of an existing ISR service.
    if(gpio_install_isr_service(ESP_INTR_FLAG_IRAM)!=ESP_OK)return false;
    gpio_config_t c{};
    c.pin_bit_mask=uint64_t{1}<<34;
    c.mode=GPIO_MODE_INPUT;
    c.pull_up_en=GPIO_PULLUP_DISABLE;
    c.pull_down_en=GPIO_PULLDOWN_DISABLE;
    c.intr_type=GPIO_INTR_POSEDGE;
    if(gpio_config(&c)!=ESP_OK)return false;
    if(gpio_isr_handler_add(GPIO_NUM_34,&Capture::on_edge,this)!=ESP_OK)return false;
    ready_=true;
    return true;
  }
  std::optional<uint32_t> snapshot(){
    if(!ready_)return std::nullopt;
    portENTER_CRITICAL(&mux_);
    uint32_t n=edges_;
    portEXIT_CRITICAL(&mux_);
    return n;
  }
 private:
  static void IRAM_ATTR on_edge(void *arg){
    auto &self=*static_cast<Capture*>(arg);
    portENTER_CRITICAL_ISR(&self.mux_);
    self.edges_=self.edges_+1u;
    portEXIT_CRITICAL_ISR(&self.mux_);
  }
  portMUX_TYPE mux_=portMUX_INITIALIZER_UNLOCKED;
  volatile uint32_t edges_=0;
  bool attempted_=false,ready_=false;
};
inline Capture &capture(){static Capture object;return object;}
inline Window &window(){static Window object;return object;}
}
