#pragma once
#include "motor_b137.h"
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
// Fan request lines GPIO27 (on/off) and GPIO32 (next stage), active low for 50 ms.
// They stay untouched inputs until the first start after an explicit release.
namespace venta_b137 {
class Hardware {
 public:
  uint32_t now_ms()const{return uint32_t(esp_timer_get_time()/1000);}
  std::optional<uint8_t> read_mask(){return fan_observation::read_matching_mask();}
  bool prepare_timer(void(*f)(void*),void*a){
    if(timer_)return false;
    esp_timer_create_args_t c{};c.callback=f;c.arg=a;c.dispatch_method=ESP_TIMER_TASK;c.name="venta_fan";
    return esp_timer_create(&c,&timer_)==ESP_OK;
  }
  bool high(pulse_output::Line l){return gpio_set_level(pin(l),1)==ESP_OK;}
  bool low(pulse_output::Line l){return gpio_set_level(pin(l),0)==ESP_OK;}
  bool output(pulse_output::Line l){return gpio_set_direction(pin(l),GPIO_MODE_OUTPUT)==ESP_OK;}
  bool input(pulse_output::Line l){return gpio_set_direction(pin(l),GPIO_MODE_INPUT)==ESP_OK;}
  bool schedule(uint32_t ms){return timer_&&esp_timer_start_once(timer_,1000ULL*ms)==ESP_OK;}
 private:
  static constexpr gpio_num_t pin(pulse_output::Line l){return l==pulse_output::Line::Power?GPIO_NUM_27:GPIO_NUM_32;}
  esp_timer_handle_t timer_=nullptr;
};
inline Shared shared;
inline std::atomic<bool> running{false};
inline void fan_task(void*){
  static Hardware hw;static Controller<Hardware> fan(hw,shared);
  auto last=xTaskGetTickCount();
  for(;;){fan.tick();vTaskDelayUntil(&last,pdMS_TO_TICKS(20));}
}
// Call after the inputs are configured. Without a permit the task only watches.
inline bool start(){
  if(running.load())return true;
  const bool ok=xTaskCreatePinnedToCore(fan_task,"venta_fan",4096,nullptr,18,nullptr,1)==pdPASS;
  running.store(ok);return ok;
}
// Display brightness as in the original: 5 kHz, 10 bit, GPIO4 = running, GPIO12 = standby light.
class Backlight {
 public:
  bool active()const{return ready_;}
  void set(uint16_t a,uint16_t b){
    if(!ready_&&!init())return;
    write(LEDC_CHANNEL_0,a,a_);write(LEDC_CHANNEL_1,b,b_);
  }
 private:
  bool init(){
    if(tried_)return false;
    tried_=true;
    ledc_timer_config_t t{};t.speed_mode=LEDC_HIGH_SPEED_MODE;t.duty_resolution=LEDC_TIMER_10_BIT;t.timer_num=LEDC_TIMER_0;t.freq_hz=5000;t.clk_cfg=LEDC_AUTO_CLK;
    if(ledc_timer_config(&t)!=ESP_OK)return false;
    for(int i=0;i<2;++i){
      ledc_channel_config_t c{};c.gpio_num=i?GPIO_NUM_12:GPIO_NUM_4;c.speed_mode=LEDC_HIGH_SPEED_MODE;c.channel=i?LEDC_CHANNEL_1:LEDC_CHANNEL_0;c.timer_sel=LEDC_TIMER_0;c.duty=0;c.hpoint=0;
      if(ledc_channel_config(&c)!=ESP_OK)return false;
    }
    return ready_=true;
  }
  static void write(ledc_channel_t c,uint16_t v,int &old){
    if(old==v||v>1024)return;
    if(ledc_set_duty(LEDC_HIGH_SPEED_MODE,c,v)==ESP_OK&&ledc_update_duty(LEDC_HIGH_SPEED_MODE,c)==ESP_OK)old=v;
  }
  bool tried_=false,ready_=false;
  int a_=0,b_=0;
};
inline Backlight backlight;
}
