// Catch2 main TU + dispatcher tests for midi_helper.c
//
// These characterize the existing dispatcher behavior: routing by connected
// modeller type, MIDI float scaling against the real parameter tables, and
// the incoming-buffer parser (program changes, control changes, USB-MIDI
// header/timestamp handling). The dispatcher source is unchanged; any failing
// assertion means the expected value disagrees with the source — correct the
// test, never the production code.

#define CATCH_CONFIG_MAIN
#include "catch_amalgamated.hpp"

extern "C" {
#include "esp_types.h"
#include "usb/usb_host.h"
#include "midi_helper.h"
#include "usb_comms.h"
#include "control.h"
#include "tonex_params.h"
#include "valeton_params.h"
#include "stub_impl.h"
}

using Catch::Approx;

// [smoke] ------------------------------------------------------------------
TEST_CASE("harness smoke: boolean midi 127 -> 1.0", "[smoke]") {
    REQUIRE(midi_helper_boolean_midi_to_float(127) == 1.0f);
    REQUIRE(midi_helper_boolean_midi_to_float(0) == 0.0f);
}

// [scale] ------------------------------------------------------------------
TEST_CASE("tonex table endpoints", "[scale]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);

    // TONEX_PARAM_NOISE_GATE_RELEASE: Min=5, Max=500
    REQUIRE(midi_helper_scale_midi_to_float(TONEX_PARAM_NOISE_GATE_RELEASE, 0)
            == Approx(5.0f));
    REQUIRE(midi_helper_scale_midi_to_float(TONEX_PARAM_NOISE_GATE_RELEASE, 127)
            == Approx(500.0f));
    // Midpoint: min + (64/127)*(max-min)
    float expected = 5.0f + (64.0f / 127.0f) * 495.0f;
    REQUIRE(midi_helper_scale_midi_to_float(TONEX_PARAM_NOISE_GATE_RELEASE, 64)
            == Approx(expected));
}

TEST_CASE("valeton table when GP5 connected", "[scale]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);

    // VALETON_GLOBAL_BPM: Min=40, Max=240
    REQUIRE(midi_helper_scale_midi_to_float(VALETON_GLOBAL_BPM, 0)
            == Approx(40.0f));
    REQUIRE(midi_helper_scale_midi_to_float(VALETON_GLOBAL_BPM, 127)
            == Approx(240.0f));
}

TEST_CASE("out of range index -> 0.0", "[scale]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);

    // TONEX_GLOBAL_LAST is past the end of the tonex table -> get_min_max fails
    REQUIRE(midi_helper_scale_midi_to_float(TONEX_GLOBAL_LAST, 64) == 0.0f);
}

// [routing] ----------------------------------------------------------------
TEST_CASE("adjust_param_via_midi routes to tonex path", "[routing]") {
    uint8_t types[] = {
        AMP_MODELLER_NONE,
        AMP_MODELLER_TONEX_ONE,
        AMP_MODELLER_TONEX,
        AMP_MODELLER_TONEX_ONE_PLUS,
        AMP_MODELLER_TONEX_PLUG,
    };
    for (uint8_t t : types) {
        test_stubs_reset();
        test_stubs_set_modeller_type(t);
        // Tonex CC 87 = preset up
        REQUIRE(midi_helper_adjust_param_via_midi(87, 0) == ESP_OK);
        REQUIRE(test_stubs_preset_up_count() == 1);
    }
}

TEST_CASE("adjust_param_via_midi routes to valeton path for GP5", "[routing]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);
    // Valeton CC 117 = preset up
    REQUIRE(midi_helper_adjust_param_via_midi(117, 0) == ESP_OK);
    REQUIRE(test_stubs_preset_up_count() == 1);
}

TEST_CASE("get_param_for_change_num routes correctly", "[routing]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    // Tonex CC 1 -> TONEX_PARAM_DELAY_POST
    REQUIRE(midi_helper_get_param_for_change_num(1, 0, 0) == TONEX_PARAM_DELAY_POST);

    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_VALETON_GP5);
    // Valeton CC 0 -> VALETON_PARAM_NR_ENABLE
    REQUIRE(midi_helper_get_param_for_change_num(0, 0, 0) == VALETON_PARAM_NR_ENABLE);
}

// [incoming] ---------------------------------------------------------------
TEST_CASE("length < 2 -> 0", "[incoming]") {
    test_stubs_reset();
    uint8_t buf[] = {0xC0};
    REQUIRE(midi_helper_process_incoming_data(buf, 1, 0, 1) == 0);
}

TEST_CASE("program change on channel -> preset via pc map", "[incoming]") {
    test_stubs_reset();
    uint8_t pc_map[] = {0, 10, 20, 30};
    test_stubs_set_pc_map(pc_map, 4);
    uint8_t buf[] = {0xC0, 2};  // channel 0, program 2
    REQUIRE(midi_helper_process_incoming_data(buf, 2, 0, 1) == 1);
    REQUIRE(test_stubs_preset_index_count() == 1);
    REQUIRE(test_stubs_get_preset_index(0) == 20);
}

TEST_CASE("program change on wrong channel -> no preset", "[incoming]") {
    test_stubs_reset();
    uint8_t pc_map[] = {0, 10, 20, 30};
    test_stubs_set_pc_map(pc_map, 4);
    uint8_t buf[] = {0xC3, 2};  // channel 3, program 2; midi_channel 0
    REQUIRE(midi_helper_process_incoming_data(buf, 2, 0, 1) == 1);
    REQUIRE(test_stubs_preset_index_count() == 0);
}

TEST_CASE("CC enabled on channel -> param adjusted", "[incoming]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    uint8_t buf[] = {0xB0, 87, 0};  // channel 0, CC 87 (preset up)
    REQUIRE(midi_helper_process_incoming_data(buf, 3, 0, 1) == 1);
    REQUIRE(test_stubs_preset_up_count() == 1);
}

TEST_CASE("CC disabled -> nothing", "[incoming]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    uint8_t buf[] = {0xB0, 87, 0};
    REQUIRE(midi_helper_process_incoming_data(buf, 3, 0, 0) == 1);
    REQUIRE(test_stubs_preset_up_count() == 0);
}

TEST_CASE("multiple CC pairs in one buffer", "[incoming]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    // CC 86 (preset down), CC 87 (preset up), CC 10 (tap tempo)
    uint8_t buf[] = {0xB0, 86, 0, 87, 0, 10, 0};
    REQUIRE(midi_helper_process_incoming_data(buf, 7, 0, 1) == 1);
    REQUIRE(test_stubs_preset_down_count() == 1);
    REQUIRE(test_stubs_preset_up_count() == 1);
    REQUIRE(test_stubs_tap_tempo_count() == 1);
}

TEST_CASE("USB-MIDI header + timestamp skipped", "[incoming]") {
    test_stubs_reset();
    uint8_t pc_map[] = {0, 10, 20, 30};
    test_stubs_set_pc_map(pc_map, 4);
    // 0x81 = header (bit7 set, bit6 clear), 0x82 = timestamp (bit7 set),
    // then PC channel 0 program 2
    uint8_t buf[] = {0x81, 0x82, 0xC0, 2};
    REQUIRE(midi_helper_process_incoming_data(buf, 4, 0, 1) == 1);
    REQUIRE(test_stubs_preset_index_count() == 1);
    REQUIRE(test_stubs_get_preset_index(0) == 20);
}

TEST_CASE("unknown command -> continues, returns 1", "[incoming]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    uint8_t buf[] = {0x90, 60, 100};  // note on
    REQUIRE(midi_helper_process_incoming_data(buf, 3, 0, 1) == 1);
}

// Review Focus 1: CC then timestamp then PC in one buffer.
TEST_CASE("CC then timestamp then PC in one buffer", "[incoming]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    uint8_t pc_map[] = {0, 10, 20, 30};
    test_stubs_set_pc_map(pc_map, 4);
    // CC 87 (preset up), then timestamp 0x82, then PC channel 0 program 2
    uint8_t buf[] = {0xB0, 87, 0, 0x82, 0xC0, 2};
    REQUIRE(midi_helper_process_incoming_data(buf, 6, 0, 1) == 1);
    REQUIRE(test_stubs_preset_up_count() == 1);
    REQUIRE(test_stubs_preset_index_count() == 1);
    REQUIRE(test_stubs_get_preset_index(0) == 20);
}

// Review Focus 2: exact-length buffer, nothing after a complete message.
TEST_CASE("exact-length buffer, no trailing byte", "[incoming]") {
    test_stubs_reset();
    test_stubs_set_modeller_type(AMP_MODELLER_TONEX_ONE);
    uint8_t buf[] = {0xB0, 87, 0};  // exactly one CC, nothing after
    REQUIRE(midi_helper_process_incoming_data(buf, 3, 0, 1) == 1);
    REQUIRE(test_stubs_preset_up_count() == 1);
}