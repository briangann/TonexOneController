#pragma once

/* Host stub of ESP-IDF esp_types.h: the only parts the five tested
 * sources use. The real IDF esp_types.h provides stdint to project
 * headers that use uint8_t/uint16_t without includes of their own. */
#include <stdint.h>

typedef int esp_err_t;

#define ESP_OK   0
#define ESP_FAIL (-1)