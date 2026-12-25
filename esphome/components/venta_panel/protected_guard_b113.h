#pragma once
#include "sdkconfig.h"
#if defined(CONFIG_ESP_PHY_CALIBRATION_AND_DATA_STORAGE) && CONFIG_ESP_PHY_CALIBRATION_AND_DATA_STORAGE
#error "B113 forbids PHY calibration storage in shared NVS"
#endif
#ifdef VENTA_NVS_ENABLE_WRITES
#error "B113 forbids local NVS write profile"
#endif
