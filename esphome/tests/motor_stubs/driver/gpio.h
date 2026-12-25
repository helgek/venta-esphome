#pragma once
#include <cstdint>
// Host witness ONLY, never copied into the ESP32 target build.
using gpio_num_t=int;
using esp_err_t=int;
inline constexpr esp_err_t ESP_OK=0;
inline constexpr gpio_num_t GPIO_NUM_13=13,GPIO_NUM_17=17,GPIO_NUM_18=18,GPIO_NUM_19=19,
 GPIO_NUM_23=23,GPIO_NUM_27=27,GPIO_NUM_32=32,GPIO_NUM_35=35;
inline constexpr int GPIO_MODE_INPUT=1,GPIO_MODE_OUTPUT=2,GPIO_PULLUP_ENABLE=1,GPIO_PULLUP_DISABLE=0,
 GPIO_PULLDOWN_DISABLE=0,GPIO_INTR_DISABLE=0;
struct gpio_config_t {uint64_t pin_bit_mask=0;int mode=0,pull_up_en=0,pull_down_en=0,intr_type=0;};
inline unsigned mock_gpio_calls=0;
inline esp_err_t gpio_config(const gpio_config_t*){++mock_gpio_calls;return ESP_OK;}
inline esp_err_t gpio_set_level(gpio_num_t,int){++mock_gpio_calls;return ESP_OK;}
inline esp_err_t gpio_set_direction(gpio_num_t,int){++mock_gpio_calls;return ESP_OK;}
inline int gpio_get_level(gpio_num_t){++mock_gpio_calls;return 1;}
