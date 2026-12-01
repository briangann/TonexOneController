#pragma once

/* Host stub of FreeRTOS.h: base types only. */

#define pdTRUE            1
#define pdFALSE           0
#define pdMS_TO_TICKS(ms) (ms)

typedef unsigned long TickType_t;
typedef int BaseType_t;