/*
 Copyright (C) 2026  Greg Smith

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

*/

#include <stdint.h>
#include <string.h>

#include "esp_types.h"
#include "usb/usb_host.h"
#include "usb_comms.h"
#include "control.h"
#include "freertos/semphr.h"
#include "stub_impl.h"

#define RECORD_CAP 64

static uint8_t s_modeller_type;
static uint8_t s_max_presets;
static uint8_t s_pc_map[128];
static uint32_t s_current_preset;

static int s_modify_param_count;
static uint16_t s_modify_param_index[RECORD_CAP];
static float s_modify_param_value[RECORD_CAP];

static int s_preset_index_count;
static uint8_t s_preset_index[RECORD_CAP];

static int s_preset_up_count;
static int s_preset_down_count;
static int s_ab_bank_up_count;
static int s_ab_bank_down_count;
static int s_tap_tempo_count;

static int s_tuner_count;
static uint8_t s_tuner_state[RECORD_CAP];

static int s_slot_a_count;
static uint32_t s_slot_a[RECORD_CAP];
static int s_slot_b_count;
static uint32_t s_slot_b[RECORD_CAP];

/****************************************************************************
* NAME:        test_stubs_reset
* DESCRIPTION: Reset all recorded calls and configuration to defaults
* PARAMETERS:  none
* RETURN:      none
* NOTES:       call at the start of every test
*****************************************************************************/
void test_stubs_reset(void)
{
    s_modeller_type = AMP_MODELLER_NONE;
    s_max_presets = 0;
    memset(s_pc_map, 0, sizeof(s_pc_map));
    s_current_preset = 0;
    s_modify_param_count = 0;
    s_preset_index_count = 0;
    s_preset_up_count = 0;
    s_preset_down_count = 0;
    s_ab_bank_up_count = 0;
    s_ab_bank_down_count = 0;
    s_tap_tempo_count = 0;
    s_tuner_count = 0;
    s_slot_a_count = 0;
    s_slot_b_count = 0;
}

/****************************************************************************
* NAME:        test_stubs_set_pc_map
* DESCRIPTION: Configure the program-change map
* PARAMETERS:  map = source array, count = number of entries
* RETURN:      none
* NOTES:       copies min(count, 128) entries, remaining entries zero
*****************************************************************************/
void test_stubs_set_pc_map(const uint8_t* map, int count)
{
    memset(s_pc_map, 0, sizeof(s_pc_map));
    if (count < 0)
    {
        count = 0;
    }
    if (count > 128)
    {
        count = 128;
    }
    memcpy(s_pc_map, map, (size_t)count);
}

void test_stubs_set_modeller_type(uint8_t type)
{
    s_modeller_type = type;
}

void test_stubs_set_max_presets(uint8_t max_presets)
{
    s_max_presets = max_presets;
}

void test_stubs_set_current_preset(uint32_t preset)
{
    s_current_preset = preset;
}

int test_stubs_modify_param_count(void)
{
    return s_modify_param_count;
}

void test_stubs_get_modify_param(int i, uint16_t* index, float* value)
{
    *index = s_modify_param_index[i];
    *value = s_modify_param_value[i];
}

int test_stubs_preset_index_count(void)
{
    return s_preset_index_count;
}

uint8_t test_stubs_get_preset_index(int i)
{
    return s_preset_index[i];
}

int test_stubs_preset_up_count(void)
{
    return s_preset_up_count;
}

int test_stubs_preset_down_count(void)
{
    return s_preset_down_count;
}

int test_stubs_ab_bank_up_count(void)
{
    return s_ab_bank_up_count;
}

int test_stubs_ab_bank_down_count(void)
{
    return s_ab_bank_down_count;
}

int test_stubs_tap_tempo_count(void)
{
    return s_tap_tempo_count;
}

int test_stubs_tuner_count(void)
{
    return s_tuner_count;
}

uint8_t test_stubs_get_tuner_state(int i)
{
    return s_tuner_state[i];
}

int test_stubs_slot_a_count(void)
{
    return s_slot_a_count;
}

uint32_t test_stubs_get_slot_a(int i)
{
    return s_slot_a[i];
}

int test_stubs_slot_b_count(void)
{
    return s_slot_b_count;
}

uint32_t test_stubs_get_slot_b(int i)
{
    return s_slot_b[i];
}

/****************************************************************************
* NAME:        boundary stubs
* DESCRIPTION: the usb_comms and control functions the real sources call;
*              configurable and/or recording
* NOTES:       declared in the real usb_comms.h / control.h
*****************************************************************************/

uint8_t usb_get_connected_modeller_type(void)
{
    return s_modeller_type;
}

uint8_t usb_get_max_presets_for_connected_modeller(void)
{
    return s_max_presets;
}

void usb_modify_parameter(uint16_t index, float value)
{
    if (s_modify_param_count < RECORD_CAP)
    {
        s_modify_param_index[s_modify_param_count] = index;
        s_modify_param_value[s_modify_param_count] = value;
        s_modify_param_count++;
    }
}

void usb_load_preset_to_slot_a(uint32_t preset)
{
    if (s_slot_a_count < RECORD_CAP)
    {
        s_slot_a[s_slot_a_count] = preset;
        s_slot_a_count++;
    }
}

void usb_load_preset_to_slot_b(uint32_t preset)
{
    if (s_slot_b_count < RECORD_CAP)
    {
        s_slot_b[s_slot_b_count] = preset;
        s_slot_b_count++;
    }
}

uint8_t* control_get_pc_map(void)
{
    return s_pc_map;
}

void control_request_preset_index(uint8_t index)
{
    if (s_preset_index_count < RECORD_CAP)
    {
        s_preset_index[s_preset_index_count] = index;
        s_preset_index_count++;
    }
}

void control_request_preset_up(void)
{
    s_preset_up_count++;
}

void control_request_preset_down(void)
{
    s_preset_down_count++;
}

void control_request_ab_bank_up(void)
{
    s_ab_bank_up_count++;
}

void control_request_ab_bank_down(void)
{
    s_ab_bank_down_count++;
}

void control_trigger_tap_tempo(void)
{
    s_tap_tempo_count++;
}

uint32_t control_get_current_preset_index(void)
{
    return s_current_preset;
}

void control_request_tuner(uint8_t state)
{
    if (s_tuner_count < RECORD_CAP)
    {
        s_tuner_state[s_tuner_count] = state;
        s_tuner_count++;
    }
}

/****************************************************************************
* NAME:        FreeRTOS semaphore stubs
* DESCRIPTION: always succeed; tests are single-threaded
*****************************************************************************/

SemaphoreHandle_t xSemaphoreCreateMutex(void)
{
    return (void*)1;
}

BaseType_t xSemaphoreTake(SemaphoreHandle_t handle, TickType_t ticks)
{
    (void)handle;
    (void)ticks;
    return pdTRUE;
}

BaseType_t xSemaphoreGive(SemaphoreHandle_t handle)
{
    (void)handle;
    return pdTRUE;
}