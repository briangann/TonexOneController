#pragma once

/* Host stub of FreeRTOS semphr.h: mutex operations always succeed
 * (tests are single-threaded; real mutex behavior is out of scope).
 * Definitions live in stub_impl.c. */
#include "freertos/FreeRTOS.h"

typedef void* SemaphoreHandle_t;

SemaphoreHandle_t xSemaphoreCreateMutex(void);
BaseType_t xSemaphoreTake(SemaphoreHandle_t handle, TickType_t ticks);
BaseType_t xSemaphoreGive(SemaphoreHandle_t handle);