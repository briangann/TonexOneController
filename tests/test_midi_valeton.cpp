// Valeton mapping tests for midi_helper_valeton.c
//
// These characterize the existing CC->parameter mapping and the special-case
// CCs (preset up/down, tap tempo, preset index). The mapping source is
// unchanged; any failing assertion means the expected value disagrees with the
// table — correct the test, never the production code.
//
// Pinned values were read from the real table/mapping on 2026-12-01.

#include "catch_amalgamated.hpp"

extern "C" {
#include "esp_types.h"
#include "usb/usb_host.h"
#include "midi_helper_valeton.h"
#include "midi_helper.h"
#include "usb_comms.h"
#include "control.h"
#include "valeton_params.h"
#include "stub_impl.h"
}

using Catch::Approx;

// get_param_for_change_num -------------------------------------------------
TEST_CASE("get_param_for_change_num: representative CCs", "[valeton]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);

    REQUIRE(midi_helper_valeton_get_param_for_change_num(0, 0, 0) == VALETON_PARAM_NR_ENABLE);
    REQUIRE(midi_helper_valeton_get_param_for_change_num(1, 0, 0) == VALETON_PARAM_PRE_ENABLE);
    REQUIRE(midi_helper_valeton_get_param_for_change_num(2, 0, 0) == VALETON_PARAM_DIST_ENABLE);
    REQUIRE(midi_helper_valeton_get_param_for_change_num(8, 0, 0) == VALETON_PARAM_RVB_ENABLE);
    REQUIRE(midi_helper_valeton_get_param_for_change_num(10, 0, 0) == VALETON_PARAM_NR_TYPE);
}

// adjust_param_via_midi ----------------------------------------------------
TEST_CASE("adjust: boolean CC 0 -> 0/127/64", "[valeton]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);

    // CC 0 value 127 -> VALETON_PARAM_NR_ENABLE = 1.0
    REQUIRE(midi_helper_valeton_adjust_param_via_midi(0, 127) == ESP_OK);
    REQUIRE(test_stubs_modify_param_count() == 1);
    uint16_t idx; float val;
    test_stubs_get_modify_param(0, &idx, &val);
    REQUIRE(idx == VALETON_PARAM_NR_ENABLE);
    REQUIRE(val == Approx(1.0f));

    // CC 0 value 0 -> 0.0
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);
    REQUIRE(midi_helper_valeton_adjust_param_via_midi(0, 0) == ESP_OK);
    REQUIRE(test_stubs_modify_param_count() == 1);
    test_stubs_get_modify_param(0, &idx, &val);
    REQUIRE(idx == VALETON_PARAM_NR_ENABLE);
    REQUIRE(val == Approx(0.0f));

    // CC 0 value 64 -> toggle (table initial value 0 -> 1.0)
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);
    REQUIRE(midi_helper_valeton_adjust_param_via_midi(0, 64) == ESP_OK);
    REQUIRE(test_stubs_modify_param_count() == 1);
    test_stubs_get_modify_param(0, &idx, &val);
    REQUIRE(idx == VALETON_PARAM_NR_ENABLE);
    REQUIRE(val == Approx(1.0f));
}

TEST_CASE("adjust: CC 116/117 preset down/up", "[valeton]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);
    REQUIRE(midi_helper_valeton_adjust_param_via_midi(116, 0) == ESP_OK);
    REQUIRE(test_stubs_preset_down_count() == 1);
    REQUIRE(test_stubs_modify_param_count() == 0);

    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);
    REQUIRE(midi_helper_valeton_adjust_param_via_midi(117, 0) == ESP_OK);
    REQUIRE(test_stubs_preset_up_count() == 1);
    REQUIRE(test_stubs_modify_param_count() == 0);
}

TEST_CASE("adjust: CC 119 tap tempo", "[valeton]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);

    REQUIRE(midi_helper_valeton_adjust_param_via_midi(119, 0) == ESP_OK);
    REQUIRE(test_stubs_tap_tempo_count() == 1);
    REQUIRE(test_stubs_modify_param_count() == 0);
}

// Review Focus 3: CC 127 preset-index boundary (off-by-one).
TEST_CASE("adjust: CC 127 preset index boundary", "[valeton]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);
    test_stubs_set_max_presets(100);

    // value 99 == max_presets - 1 -> valid
    REQUIRE(midi_helper_valeton_adjust_param_via_midi(127, 99) == ESP_OK);
    REQUIRE(test_stubs_preset_index_count() == 1);
    REQUIRE(test_stubs_get_preset_index(0) == 99);

    // value 100 == max_presets -> invalid (off-by-one)
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);
    test_stubs_set_max_presets(100);
    REQUIRE(midi_helper_valeton_adjust_param_via_midi(127, 100) == ESP_OK);
    REQUIRE(test_stubs_preset_index_count() == 0);
}

TEST_CASE("adjust: unsupported CC (126 gap) -> ESP_FAIL", "[valeton]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);

    // CC 126 is not in the switch -> default -> ESP_FAIL
    REQUIRE(midi_helper_valeton_adjust_param_via_midi(126, 0) == ESP_FAIL);
    REQUIRE(test_stubs_modify_param_count() == 0);
}