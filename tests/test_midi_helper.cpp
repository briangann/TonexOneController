// Catch2 main TU
#define CATCH_CONFIG_MAIN
#include "catch_amalgamated.hpp"

extern "C" {
#include "esp_types.h"
#include "midi_helper.h"
}

TEST_CASE("harness smoke: boolean midi 127 -> 1.0", "[smoke]") {
    REQUIRE(midi_helper_boolean_midi_to_float(127) == 1.0f);
    REQUIRE(midi_helper_boolean_midi_to_float(0) == 0.0f);
}