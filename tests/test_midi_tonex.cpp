// Tonex mapping tests for midi_helper_tonex.c
//
// These characterize the existing CC->parameter mapping and the special-case
// CCs (tuner, tap tempo, preset up/down, A/B bank, preset index). The mapping
// source is unchanged; any failing assertion means the expected value disagrees
// with the table — correct the test, never the production code.
//
// Pinned values were read from the real table/mapping on 2026-12-01.

#include "catch_amalgamated.hpp"

extern "C" {
#include "esp_types.h"
#include "usb/usb_host.h"
#include "midi_helper_tonex.h"
#include "midi_helper.h"
#include "usb_comms.h"
#include "control.h"
#include "tonex_params.h"
#include "stub_impl.h"
}

using Catch::Approx;

// get_param_for_change_num -------------------------------------------------
TEST_CASE("get_param_for_change_num: representative CCs", "[tonex]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);

    REQUIRE(midi_helper_tonex_get_param_for_change_num(1, 0, 0) == TONEX_PARAM_DELAY_POST);
    REQUIRE(midi_helper_tonex_get_param_for_change_num(2, 0, 0) == TONEX_PARAM_DELAY_ENABLE);
    REQUIRE(midi_helper_tonex_get_param_for_change_num(3, 0, 0) == TONEX_PARAM_DELAY_MODEL);
    REQUIRE(midi_helper_tonex_get_param_for_change_num(10, 0, 0) == TONEX_GLOBAL_BPM);
    REQUIRE(midi_helper_tonex_get_param_for_change_num(14, 0, 0) == TONEX_PARAM_NOISE_GATE_ENABLE);
}

// adjust_param_via_midi ----------------------------------------------------
TEST_CASE("adjust: boolean CC 1 -> 0/127 sets param value", "[tonex]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);

    // CC 1 value 127 -> TONEX_PARAM_DELAY_POST = 1.0
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(1, 127) == ESP_OK);
    REQUIRE(test_stubs_modify_param_count() == 1);
    uint16_t idx; float val;
    test_stubs_get_modify_param(0, &idx, &val);
    REQUIRE(idx == TONEX_PARAM_DELAY_POST);
    REQUIRE(val == Approx(1.0f));

    // CC 1 value 0 -> 0.0
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(1, 0) == ESP_OK);
    REQUIRE(test_stubs_modify_param_count() == 1);
    test_stubs_get_modify_param(0, &idx, &val);
    REQUIRE(idx == TONEX_PARAM_DELAY_POST);
    REQUIRE(val == Approx(0.0f));
}

TEST_CASE("adjust: CC 3 (delay model) clamps raw midi value", "[tonex]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);

    // CC 3 value 127 -> raw 127 clamped to Max (1.0)
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(3, 127) == ESP_OK);
    REQUIRE(test_stubs_modify_param_count() == 1);
    uint16_t idx; float val;
    test_stubs_get_modify_param(0, &idx, &val);
    REQUIRE(idx == TONEX_PARAM_DELAY_MODEL);
    REQUIRE(val == Approx(1.0f));

    // CC 3 value 0 -> 0.0
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(3, 0) == ESP_OK);
    REQUIRE(test_stubs_modify_param_count() == 1);
    test_stubs_get_modify_param(0, &idx, &val);
    REQUIRE(idx == TONEX_PARAM_DELAY_MODEL);
    REQUIRE(val == Approx(0.0f));
}

// Review Focus 4: 64-toggle on a parameter whose current value is 1 (not just 0).
TEST_CASE("adjust: CC 13 value 64 toggles current state", "[tonex]") {
    tModellerParameter* p;

    // Set the real table value to 0.0, then toggle -> 1.0
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    if (tonex_params_get_locked_access(&p) == ESP_OK) {
        p[TONEX_PARAM_NOISE_GATE_POST].Value = 0.0f;
        tonex_params_release_locked_access();
    }
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(13, 64) == ESP_OK);
    REQUIRE(test_stubs_modify_param_count() == 1);
    uint16_t idx; float val;
    test_stubs_get_modify_param(0, &idx, &val);
    REQUIRE(idx == TONEX_PARAM_NOISE_GATE_POST);
    REQUIRE(val == Approx(1.0f));

    // Set the real table value to 1.0, then toggle -> 0.0
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    if (tonex_params_get_locked_access(&p) == ESP_OK) {
        p[TONEX_PARAM_NOISE_GATE_POST].Value = 1.0f;
        tonex_params_release_locked_access();
    }
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(13, 64) == ESP_OK);
    REQUIRE(test_stubs_modify_param_count() == 1);
    test_stubs_get_modify_param(0, &idx, &val);
    REQUIRE(idx == TONEX_PARAM_NOISE_GATE_POST);
    REQUIRE(val == Approx(0.0f));
}

TEST_CASE("adjust: CC 9 tuner on/off", "[tonex]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);

    // CC 9 value 127 -> tuner on, no param change
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(9, 127) == ESP_OK);
    REQUIRE(test_stubs_tuner_count() == 1);
    REQUIRE(test_stubs_get_tuner_state(0) == 1);
    REQUIRE(test_stubs_modify_param_count() == 0);

    // CC 9 value 0 -> tuner off
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(9, 0) == ESP_OK);
    REQUIRE(test_stubs_tuner_count() == 1);
    REQUIRE(test_stubs_get_tuner_state(0) == 0);
    REQUIRE(test_stubs_modify_param_count() == 0);
}

TEST_CASE("adjust: CC 10 tap tempo", "[tonex]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);

    REQUIRE(midi_helper_tonex_adjust_param_via_midi(10, 0) == ESP_OK);
    REQUIRE(test_stubs_tap_tempo_count() == 1);
    REQUIRE(test_stubs_modify_param_count() == 0);
}

TEST_CASE("adjust: CC 86/87 preset down/up", "[tonex]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(86, 0) == ESP_OK);
    REQUIRE(test_stubs_preset_down_count() == 1);
    REQUIRE(test_stubs_modify_param_count() == 0);

    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(87, 0) == ESP_OK);
    REQUIRE(test_stubs_preset_up_count() == 1);
    REQUIRE(test_stubs_modify_param_count() == 0);
}

TEST_CASE("adjust: CC 89/90 A/B bank down/up", "[tonex]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(89, 0) == ESP_OK);
    REQUIRE(test_stubs_ab_bank_down_count() == 1);
    REQUIRE(test_stubs_modify_param_count() == 0);

    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(90, 0) == ESP_OK);
    REQUIRE(test_stubs_ab_bank_up_count() == 1);
    REQUIRE(test_stubs_modify_param_count() == 0);
}

// Review Focus 3: CC 127 preset-index boundary (off-by-one).
TEST_CASE("adjust: CC 127 preset index boundary", "[tonex]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    test_stubs_set_max_presets(100);

    // value 99 == max_presets - 1 -> valid
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(127, 99) == ESP_OK);
    REQUIRE(test_stubs_preset_index_count() == 1);
    REQUIRE(test_stubs_get_preset_index(0) == 99);

    // value 100 == max_presets -> invalid (off-by-one)
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    test_stubs_set_max_presets(100);
    REQUIRE(midi_helper_tonex_adjust_param_via_midi(127, 100) == ESP_OK);
    REQUIRE(test_stubs_preset_index_count() == 0);
}

TEST_CASE("adjust: unsupported CC -> ESP_FAIL", "[tonex]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);

    REQUIRE(midi_helper_tonex_adjust_param_via_midi(126, 0) == ESP_FAIL);
    REQUIRE(test_stubs_modify_param_count() == 0);
}