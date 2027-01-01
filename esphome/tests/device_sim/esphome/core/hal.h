#pragma once
namespace esphome{inline void delay(uint32_t ms){vTaskDelay(int(ms));}}
