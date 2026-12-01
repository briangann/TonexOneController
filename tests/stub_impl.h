#pragma once

/* Recording/configurable test stubs for the usb_comms and control
 * boundary functions the tested sources call. Plain C: included by
 * both the C production TUs (via stub_impl.c) and the C++ test TUs
 * (inside extern "C" blocks). */
#include <stdint.h>

// Reset all recorded calls and configuration to defaults:
//   modeller type = AMP_MODELLER_NONE, max presets = 0,
//   pc map = all zeros, current preset = 0, all counts = 0.
void test_stubs_reset(void);

// Configuration
void test_stubs_set_modeller_type(uint8_t type);
void test_stubs_set_max_presets(uint8_t max_presets);
void test_stubs_set_pc_map(const uint8_t* map, int count);   // copies min(count, 128) entries, rest zero
void test_stubs_set_current_preset(uint32_t preset);

// usb_modify_parameter(index, value)
int test_stubs_modify_param_count(void);
void test_stubs_get_modify_param(int i, uint16_t* index, float* value);

// control_request_preset_index(index)
int test_stubs_preset_index_count(void);
uint8_t test_stubs_get_preset_index(int i);

// control_request_preset_up / control_request_preset_down
int test_stubs_preset_up_count(void);
int test_stubs_preset_down_count(void);

// control_request_ab_bank_up / control_request_ab_bank_down
int test_stubs_ab_bank_up_count(void);
int test_stubs_ab_bank_down_count(void);

// control_trigger_tap_tempo
int test_stubs_tap_tempo_count(void);

// control_request_tuner(state)
int test_stubs_tuner_count(void);
uint8_t test_stubs_get_tuner_state(int i);

// usb_load_preset_to_slot_a / usb_load_preset_to_slot_b(preset)
int test_stubs_slot_a_count(void);
uint32_t test_stubs_get_slot_a(int i);
int test_stubs_slot_b_count(void);
uint32_t test_stubs_get_slot_b(int i);