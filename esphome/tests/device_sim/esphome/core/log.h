#pragma once
#include "esphome/components/logger/logger.h"
#define ESP_LOGE(t,...) esphome::logger::global_logger->write(1,'E',t,__VA_ARGS__)
#define ESP_LOGW(t,...) esphome::logger::global_logger->write(2,'W',t,__VA_ARGS__)
#define ESP_LOGI(t,...) esphome::logger::global_logger->write(3,'I',t,__VA_ARGS__)
#define ESP_LOGD(t,...) esphome::logger::global_logger->write(5,'D',t,__VA_ARGS__)
