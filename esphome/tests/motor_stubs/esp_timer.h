#pragma once
#include <cstdint>
#include "driver/gpio.h"
using esp_timer_handle_t=void*;
inline constexpr int ESP_TIMER_TASK=0;
struct esp_timer_create_args_t {void (*callback)(void*)=nullptr;void *arg=nullptr;int dispatch_method=0;const char *name=nullptr;};
inline unsigned mock_timer_actuation_calls=0;
inline int64_t mock_clock_us=0;
inline int64_t esp_timer_get_time(){return mock_clock_us;}
inline esp_err_t esp_timer_create(const esp_timer_create_args_t*,esp_timer_handle_t*){++mock_timer_actuation_calls;return ESP_OK;}
inline esp_err_t esp_timer_start_once(esp_timer_handle_t,uint64_t){++mock_timer_actuation_calls;return ESP_OK;}
