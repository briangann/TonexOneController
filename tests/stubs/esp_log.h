#pragma once

/* Host stub of ESP-IDF esp_log.h: logging is a no-op on the host. */
#include "esp_types.h"

#define ESP_LOGE(TAG, fmt, ...)
#define ESP_LOGW(TAG, fmt, ...)
#define ESP_LOGI(TAG, fmt, ...)
#define ESP_LOGD(TAG, fmt, ...)
#define ESP_LOG_BUFFER_HEX(TAG, buf, len)