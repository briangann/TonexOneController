# Host Test Coverage Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a host-side test foundation (Catch2 unit tests + skin-order check) for the Tonex Controller that runs in CI without ESP-IDF or hardware.

**Architecture:** A standalone CMake project at `tests/` compiles the five real production sources (`midi_helper*.c`, `tonex_params.c`, `valeton_params.c`) from a header-free staging directory (build-time copy) so stub headers shadow the heavy project/ESP-IDF headers while the real self-contained project headers still resolve. Boundary functions (`usb_comms`, `control`) are replaced by recording/configurable stubs; the real parameter tables are compiled in. A Python script checks `build_skins.py` file order against `enum Skins`. A new CI job runs both.

**Tech Stack:** CMake ≥3.20, Catch2 v3.5.2 (vendored amalgamated, BSL-1.0), Python 3 stdlib, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-12-01-host-test-coverage-design.md`

## Global Constraints

- **No production code changes.** The five sources in `source/main/` are compiled exactly as checked in. If one fails to compile on the host, that is a reportable finding — do not patch production code to make it pass.
- Test TUs are C++ (Catch2), written in plain-C style; stub headers and `stub_impl.*` are plain C (no C++ syntax — they are included by both C and C++ TUs).
- New source files carry the Apache 2.0 copyright header (matching existing files in `source/main/`) and use the `NAME/DESCRIPTION/PARAMETERS/RETURN/NOTES` comment-block style; 4-space indent.
- No dependencies other than the vendored Catch2 v3.5.2 amalgamated files.
- CI must not require ESP-IDF.
- The mapping tables in `midi_helper_tonex.c` / `midi_helper_valeton.c` are the source of truth for expected values; tests assert representative subsets (values below were read from the tables on 2026-12-01).

## Review Focus

Failure modes the spec implies but whose tests are not obvious from the spec's test list; each is pinned to the task that owns it:

1. A buffer where a CC pair is immediately followed by a timestamp byte, then a PC — the inner CC loop must break on the timestamp and the outer loop must continue processing. → Task 3.
2. An exact-length buffer with nothing after a complete message — must not read past `length`. → Task 3.
3. CC 127 preset-index boundary: value == `max_presets - 1` is valid, value == `max_presets` is not (off-by-one). → Tasks 4 and 5.
4. A 64-toggle on a parameter whose current value is 1 (not just 0) — must produce 0.0. → Task 4.
5. A skin-script reorder that preserves the entry set but changes order — must fail with a diff (order, not just set, is what matters). → Task 1.

---

### Task 1: Skin order check

**Files:**
- Create: `tests/check_skin_order.py`

**Interfaces:**
- Consumes: `source/main/control.h` (`enum Skins`), `source/skin_images/16bit/build_skins.py` and `source/skin_images/16bitswapped/build_skins.py` (the `files` lists; each entry's enum name is in a trailing comment).
- Produces: a script that exits 0 when both scripts' order matches the enum, exits 1 with a side-by-side diff otherwise. Task 6's CI job invokes `python3 tests/check_skin_order.py`.

- [ ] **Step 1: Write `tests/check_skin_order.py`**

Python 3, stdlib only. Parse `enum Skins` from `control.h` (entries are `NAME,` lines; the final `SKIN_MAX` has no comma, so a `NAME,` regex excludes it naturally). Parse each `build_skins.py` `files` list: entries are `"file.bin",  # ENUM_NAME` — capture the enum name from the trailing comment. Compare list-to-list (order AND set). On mismatch, print `MISMATCH: <path>` then a per-position diff (`!!` marker on differing rows) and exit 1. On success print `OK: 2 build script(s) match enum Skins (N entries)` and exit 0. Resolve paths relative to the script location (`Path(__file__).resolve().parent.parent` is the repo root).

```python
#!/usr/bin/env python3
"""Verify build_skins.py file order matches enum Skins in control.h.

The skin image order in the build scripts must match the enum order in
the controller code, or skins break silently on full-UI platforms.
"""
import re
import sys
import pathlib

REPO = pathlib.Path(__file__).resolve().parent.parent
CONTROL_H = REPO / "source" / "main" / "control.h"
BUILD_SCRIPTS = [
    REPO / "source" / "skin_images" / "16bit" / "build_skins.py",
    REPO / "source" / "skin_images" / "16bitswapped" / "build_skins.py",
]


def parse_enum_order(path):
    text = path.read_text()
    match = re.search(r"enum Skins\s*\{(.*?)\}", text, re.S)
    if not match:
        raise RuntimeError("enum Skins not found in %s" % path)
    return re.findall(r"\b([A-Z][A-Z0-9_]+)\s*,", match.group(1))


def parse_build_script_order(path):
    text = path.read_text()
    match = re.search(r"files\s*=\s*\[(.*?)\]", text, re.S)
    if not match:
        raise RuntimeError("files list not found in %s" % path)
    entries = re.findall(r'"[^"]+"\s*,?\s*#\s*([A-Z][A-Z0-9_]+)', match.group(1))
    return entries


def main():
    enum_order = parse_enum_order(CONTROL_H)
    failures = []
    for script in BUILD_SCRIPTS:
        script_order = parse_build_script_order(script)
        if script_order != enum_order:
            failures.append((script, script_order, enum_order))

    for script, script_order, enum_order in failures:
        print("MISMATCH: %s" % script)
        for i in range(max(len(script_order), len(enum_order))):
            s = script_order[i] if i < len(script_order) else "<missing>"
            e = enum_order[i] if i < len(enum_order) else "<missing>"
            marker = "  " if s == e else "!!"
            print("  %s pos %d: script=%s  enum=%s" % (marker, i, s, e))

    if failures:
        sys.exit(1)
    print("OK: %d build script(s) match enum Skins (%d entries)"
          % (len(BUILD_SCRIPTS), len(enum_order)))


if __name__ == "__main__":
    main()
```

- [ ] **Step 2: Run it — verify it passes on the current tree**

Run: `python3 tests/check_skin_order.py`
Expected: `OK: 2 build script(s) match enum Skins (50 entries)`, exit 0.

- [ ] **Step 3: Verify it detects an order-only mismatch (Review Focus 5)**

Temporarily swap the two trailing comment names of the first two entries in `source/skin_images/16bit/build_skins.py` (change `# AMP_SKIN_JCM,` to `# AMP_SKIN_SILVERFACE,` and vice versa — filenames untouched, so the set is preserved but the order is not).
Run: `python3 tests/check_skin_order.py`
Expected: `MISMATCH: .../16bit/build_skins.py` with `!!` on positions 0 and 1, exit 1.
Then `git checkout -- source/skin_images/16bit/build_skins.py` to revert, and re-run to confirm it passes again.

- [ ] **Step 4: Commit**

```bash
git add tests/check_skin_order.py
git commit -m "test: add skin order check script"
```

---

### Task 2: Test harness skeleton

**Files:**
- Create: `tests/CMakeLists.txt`
- Create: `tests/third_party/catch2/catch_amalgamated.hpp`, `tests/third_party/catch2/catch_amalgamated.cpp`, `tests/third_party/catch2/LICENSE.txt` (vendored from Catch2 v3.5.2 `extras/`)
- Create: `tests/stubs/esp_types.h`, `tests/stubs/esp_log.h`, `tests/stubs/esp_check.h`, `tests/stubs/sdkconfig.h`, `tests/stubs/freertos/FreeRTOS.h`, `tests/stubs/freertos/task.h`, `tests/stubs/freertos/semphr.h`, `tests/stubs/nvs_flash.h`, `tests/stubs/esp_vfs.h`, `tests/stubs/esp_vfs_fat.h`, `tests/stubs/esp_ota_ops.h`, `tests/stubs/usb/usb_host.h`, `tests/stubs/usb/cdc_acm_host.h`, `tests/stubs/main.h`, `tests/stubs/display.h`, `tests/stubs/usb_tonex_one.h`
- Create: `tests/stub_impl.h`, `tests/stub_impl.c`
- Create: `tests/test_midi_helper.cpp` (smoke test only; Tasks 3-5 extend it)
- Create: `tests/test_midi_tonex.cpp`, `tests/test_midi_valeton.cpp` (empty Catch2 TUs so the CMake target is complete; Tasks 4-5 fill them)

**Interfaces:**
- Consumes: the five real sources in `source/main/` and the real self-contained headers `control.h`, `usb_comms.h`, `tonex_params.h`, `valeton_params.h`, `midi_helper.h`, `midi_helper_tonex.h`, `midi_helper_valeton.h` (zero `#include`s each — verified).
- Produces:
  - CMake executable target `host_tests` (single binary, one CTest entry), built with `cmake -S tests -B tests/build && cmake --build tests/build`, run with `ctest --test-dir tests/build`.
  - The `stub_impl.h` C API (exact signatures below) — Tasks 3-5 call it to configure the boundary and read recorded side effects.
  - Staging: the five real `.c` files are copied to `${CMAKE_BINARY_DIR}/staged/` at configure time (`configure_file(... COPYONLY)` re-copies on content change) and compiled from there.

**Stub header contents** (all plain C, `#pragma once`):

- `esp_types.h`: `#include <stdint.h>` (the real project headers use uint8_t/uint16_t with no includes of their own — the real IDF `esp_types.h` is what provides stdint in firmware builds), `typedef int esp_err_t;`, `#define ESP_OK 0`, `#define ESP_FAIL (-1)`. (The only ESP-IDF error constants the five sources use — verified.)
- `esp_log.h`: `#include "esp_types.h"`; `ESP_LOGE/W/I/D(TAG, fmt, ...)` → empty variadic macros; `ESP_LOG_BUFFER_HEX(TAG, buf, len)` → empty.
- `esp_check.h`: `#include "esp_types.h"`; `ESP_RETURN_ON_ERROR(x, TAG, ret)` and `ESP_RETURN_IF_ERROR(x)` → empty (the five sources do not use them; near-empty is fine).
- `sdkconfig.h`: empty. The only `CONFIG_*` the sources use is `CONFIG_TONEX_CONTROLLER_DISPLAY_FULL_UI` inside `#if` guards in `midi_helper_tonex.c` — leaving it undefined excludes that tuner-UI hook (a display concern, out of scope).
- `freertos/FreeRTOS.h`: `#define pdTRUE 1`, `#define pdFALSE 0`, `#define pdMS_TO_TICKS(ms) (ms)`, `typedef unsigned long TickType_t;`, `typedef int BaseType_t;`.
- `freertos/semphr.h`: `#include "freertos/FreeRTOS.h"`; `typedef void* SemaphoreHandle_t;`, `SemaphoreHandle_t xSemaphoreCreateMutex(void);` (returns `(void*)1`), `BaseType_t xSemaphoreTake(SemaphoreHandle_t, TickType_t);` (always returns `pdTRUE`), `BaseType_t xSemaphoreGive(SemaphoreHandle_t);` (returns `pdTRUE`).
- `freertos/task.h`, `nvs_flash.h`, `esp_vfs.h`, `esp_vfs_fat.h`, `esp_ota_ops.h`, `usb/usb_host.h`, `usb/cdc_acm_host.h`, `display.h`, `usb_tonex_one.h`: empty.
- `main.h`: `#define DEBUG_LOG_MIDI(x)` → empty (used by `midi_helper.c`).

**`stub_impl.h`** (exact API — this is what Tasks 3-5 program against):

```c
#pragma once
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
```

**`stub_impl.c`**: implements the API above (static recording arrays, generous fixed capacity e.g. 64 entries) plus the boundary functions the real sources call, declared in the real headers: `usb_get_connected_modeller_type()`, `usb_get_max_presets_for_connected_modeller()`, `usb_modify_parameter()`, `usb_load_preset_to_slot_a()`, `usb_load_preset_to_slot_b()`, `control_get_pc_map()` (returns pointer to the static 128-byte map), `control_request_preset_index()`, `control_request_preset_up()`, `control_request_preset_down()`, `control_request_ab_bank_up()`, `control_request_ab_bank_down()`, `control_trigger_tap_tempo()`, `control_get_current_preset_index()`, `control_request_tuner()`. Includes `usb_comms.h` and `control.h` (real headers) inside `extern "C"` is not needed here — this file is C; just include them normally.

- [ ] **Step 1: Vendor Catch2 v3.5.2**

Download the Catch2 v3.5.2 release tarball and copy `extras/catch_amalgamated.hpp`, `extras/catch_amalgamated.cpp`, and `LICENSE.txt` into `tests/third_party/catch2/`. Verify the copied header starts with the `// Catch v3.5.2` banner comment.

- [ ] **Step 2: Write the stub headers, `stub_impl.h`, `stub_impl.c`, and `tests/CMakeLists.txt`**

`CMakeLists.txt` (exact structure):

```cmake
cmake_minimum_required(VERSION 3.20)
project(host_tests C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Stage the real production sources into a header-free directory: the C
# preprocessor searches the .c file's own directory before -I paths, so
# compiling them in place would pick up the real display.h / main.h.
set(SOURCE_MAIN_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../source/main)
set(STAGE_DIR ${CMAKE_BINARY_DIR}/staged)
file(MAKE_DIRECTORY ${STAGE_DIR})
set(STAGED_SOURCES
    midi_helper.c
    midi_helper_tonex.c
    midi_helper_valeton.c
    tonex_params.c
    valeton_params.c
)
set(STAGED_FILES "")
foreach(src IN LISTS STAGED_SOURCES)
    configure_file(${SOURCE_MAIN_DIR}/${src} ${STAGE_DIR}/${src} COPYONLY)
    list(APPEND STAGED_FILES ${STAGE_DIR}/${src})
endforeach()

add_library(catch2 STATIC third_party/catch2/catch_amalgamated.cpp)
target_include_directories(catch2 PUBLIC third_party/catch2)

add_library(under_test STATIC ${STAGED_FILES} stub_impl.c)
target_include_directories(under_test PUBLIC
    stubs
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${SOURCE_MAIN_DIR})

add_executable(host_tests
    test_midi_helper.cpp
    test_midi_tonex.cpp
    test_midi_valeton.cpp
)
target_link_libraries(host_tests PRIVATE under_test catch2)

enable_testing()
add_test(NAME host_tests COMMAND host_tests)
```

If the C compiler rejects something at C99, bump `CMAKE_C_STANDARD` (note it in the commit message).

- [ ] **Step 3: Write the smoke test TUs**

`tests/test_midi_helper.cpp`:

```cpp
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
```

`tests/test_midi_tonex.cpp` and `tests/test_midi_valeton.cpp`: a single placeholder test each so the TUs are not empty (e.g. `TEST_CASE("placeholder", "[placeholder]") { SUCCEED(); }`) — Tasks 4-5 replace them.

- [ ] **Step 4: Build and run — verify the five real sources compile on the host**

Run:
```
cmake -S tests -B tests/build
cmake --build tests/build
ctest --test-dir tests/build --output-on-failure
```
Expected: clean build; `1/1 Test #1: host_tests ... Passed`.
If a real source fails to compile, the missing piece is almost always another stub header declaration the compiler reports — add it to the stubs (plain C) and rebuild. Do NOT modify anything under `source/`.

- [ ] **Step 5: Commit**

```bash
git add tests/
git commit -m "test: add host test harness (Catch2, stubs, source staging)"
```

---

### Task 3: Dispatcher tests (`midi_helper.c`)

**Files:**
- Modify: `tests/test_midi_helper.cpp` (replace the smoke TU; keep `CATCH_CONFIG_MAIN`)

**Interfaces:**
- Consumes: `stub_impl.h` API (Task 2), real headers `midi_helper.h`, `usb_comms.h` (enum `AmpModellers`: `AMP_MODELLER_NONE`=0, `AMP_MODELLER_TONEX_ONE`=1, `AMP_MODELLER_TONEX`=2, `AMP_MODELLER_VALETON_GP5`=3, `AMP_MODELLER_TONEX_ONE_PLUS`=4, `AMP_MODELLER_TONEX_PLUG`=5), `tonex_params.h`, `valeton_params.h`.
- Produces: nothing for later tasks (leaf test task).

Pinned table values (read from the real tables 2026-12-01):
- `TONEX_PARAM_NOISE_GATE_RELEASE` (enum value 3): Min=5, Max=500.
- `VALETON_GLOBAL_BPM`: Min=40, Max=240.
- Tonex CC 87 = preset up; Valeton CC 117 = preset up (used to prove routing).
- Tonex CC 1 → `TONEX_PARAM_DELAY_POST`; Valeton CC 0 → `VALETON_PARAM_NR_ENABLE`.

Include block for the TU (all real headers, C linkage):

```cpp
#define CATCH_CONFIG_MAIN
#include "catch_amalgamated.hpp"

extern "C" {
#include "esp_types.h"
#include "midi_helper.h"
#include "usb_comms.h"
#include "tonex_params.h"
#include "valeton_params.h"
#include "stub_impl.h"
}
```

- [ ] **Step 1: Write the test cases**

All tests start with `test_stubs_reset()`. Use `Approx` for floats.

- `[scale]` "tonex table endpoints": set modeller `AMP_MODELLER_TONEX_ONE`. `midi_helper_scale_midi_to_float(TONEX_PARAM_NOISE_GATE_RELEASE, 0)` ≈ 5.0; `(..., 127)` ≈ 500.0; `(..., 64)` ≈ `5.0f + (64.0f/127.0f)*495.0f`.
- `[scale]` "valeton table when GP5 connected": set modeller `AMP_MODELLER_VALETON_GP5`. `midi_helper_scale_midi_to_float(VALETON_GLOBAL_BPM, 0)` ≈ 40.0; `(..., 127)` ≈ 240.0.
- `[scale]` "out of range index -> 0.0": Tonex modeller; `midi_helper_scale_midi_to_float(TONEX_GLOBAL_LAST, 64)` == 0.0.
- `[routing]` "adjust_param_via_midi routes to tonex path": for each of `AMP_MODELLER_NONE, AMP_MODELLER_TONEX_ONE, AMP_MODELLER_TONEX, AMP_MODELLER_TONEX_ONE_PLUS, AMP_MODELLER_TONEX_PLUG` (reset per iteration): `midi_helper_adjust_param_via_midi(87, 0)` returns `ESP_OK` and `test_stubs_preset_up_count() == 1`.
- `[routing]` "adjust_param_via_midi routes to valeton path for GP5": GP5; `midi_helper_adjust_param_via_midi(117, 0)` returns `ESP_OK`, `test_stubs_preset_up_count() == 1`.
- `[routing]` "get_param_for_change_num routes correctly": Tonex; `midi_helper_get_param_for_change_num(1, 0, 0) == TONEX_PARAM_DELAY_POST`. GP5; `midi_helper_get_param_for_change_num(0, 0, 0) == VALETON_PARAM_NR_ENABLE`.
- `[incoming]` "length < 2 -> 0": buffer `{0xC0}`, length 1 → returns 0.
- `[incoming]` "program change on channel -> preset via pc map": pc map `{0, 10, 20, 30}`; buffer `{0xC0, 2}` (channel 0, program 2), channel 0 → returns 1; `test_stubs_preset_index_count() == 1`; `test_stubs_get_preset_index(0) == 20`.
- `[incoming]` "program change on wrong channel -> no preset": buffer `{0xC3, 2}`, channel 0 → returns 1; `test_stubs_preset_index_count() == 0`.
- `[incoming]` "CC enabled on channel -> param adjusted": Tonex; buffer `{0xB0, 87, 0}`, channel 0, `enable_CC` 1 → returns 1; `test_stubs_preset_up_count() == 1`.
- `[incoming]` "CC disabled -> nothing": same buffer, `enable_CC` 0 → returns 1; `test_stubs_preset_up_count() == 0`.
- `[incoming]` "multiple CC pairs in one buffer": Tonex; buffer `{0xB0, 86, 0, 87, 0, 10, 0}` (preset down, preset up, tap tempo) → returns 1; `test_stubs_preset_down_count() == 1`, `test_stubs_preset_up_count() == 1`, `test_stubs_tap_tempo_count() == 1`.
- `[incoming]` "USB-MIDI header + timestamp skipped": pc map `{0, 10, 20, 30}`; buffer `{0x81, 0x82, 0xC0, 2}` — `0x81` is the header byte (bit 7 set, bit 6 clear), `0x82` the timestamp (bit 7 set), then a PC on channel 0 program 2 → returns 1; `test_stubs_get_preset_index(0) == 20`.
- `[incoming]` "unknown command -> continues, returns 1": buffer `{0x90, 60, 100}` (note on) → returns 1.
- `[incoming]` "CC then timestamp then PC in one buffer" (Review Focus 1): Tonex; pc map `{0, 10, 20, 30}`; buffer `{0xB0, 87, 0, 0x82, 0xC0, 2}` → returns 1; `test_stubs_preset_up_count() == 1`; `test_stubs_preset_index_count() == 1`; `test_stubs_get_preset_index(0) == 20`.
- `[incoming]` "exact-length buffer, no trailing byte" (Review Focus 2): Tonex; buffer `{0xB0, 87, 0}` (exactly one CC, nothing after) → returns 1; `test_stubs_preset_up_count() == 1`.

- [ ] **Step 2: Build and run**

Run:
```
cmake --build tests/build
ctest --test-dir tests/build --output-on-failure
```
Expected: PASS (these characterize existing behavior; the dispatcher source is unchanged). If a case fails, the expected value disagrees with the source — re-read the relevant section of `source/main/midi_helper.c` and correct the test (never the production code).

- [ ] **Step 3: Commit**

```bash
git add tests/test_midi_helper.cpp
git commit -m "test: add midi_helper dispatcher tests"
```

---

### Task 4: Tonex mapping tests (`midi_helper_tonex.c`)

**Files:**
- Modify: `tests/test_midi_tonex.cpp` (replace placeholder)

**Interfaces:**
- Consumes: `stub_impl.h` API (Task 2), real headers `midi_helper_tonex.h`, `usb_comms.h`, `tonex_params.h` (incl. `tModellerParameter` and `tonex_params_get_locked_access()` / `tonex_params_release_locked_access()` for setting current parameter values in the real table), `stub_impl.h`.
- Produces: nothing for later tasks (leaf test task).

Pinned values (read from the real table/mapping 2026-12-01):
- `get_param_for_change_num`: CC 1 → `TONEX_PARAM_DELAY_POST`, CC 2 → `TONEX_PARAM_DELAY_ENABLE`, CC 3 → `TONEX_PARAM_DELAY_MODEL`, CC 10 → `TONEX_GLOBAL_BPM`, CC 14 → `TONEX_PARAM_NOISE_GATE_ENABLE`.
- `adjust_param_via_midi`: CC 1 → `TONEX_PARAM_DELAY_POST` (boolean, Min 0 Max 1); CC 3 → `TONEX_PARAM_DELAY_MODEL` (Min 0 Max 1, raw value clamped); CC 9 → tuner (`control_request_tuner(1)` for value 127, `control_request_tuner(0)` otherwise, no param change); CC 10 → `control_trigger_tap_tempo()` (no param change); CC 13 → `TONEX_PARAM_NOISE_GATE_POST` (boolean, table initial value 0); CC 86 → `control_request_preset_down()`; CC 87 → `control_request_preset_up()`; CC 89/90 → `control_request_ab_bank_down()/up()`; CC 127 → `control_request_preset_index(midi_value)` only when `midi_value < usb_get_max_presets_for_connected_modeller()`; default → `ESP_FAIL`.

Include block:

```cpp
#include "catch_amalgamated.hpp"

extern "C" {
#include "esp_types.h"
#include "midi_helper_tonex.h"
#include "midi_helper.h"
#include "usb_comms.h"
#include "tonex_params.h"
#include "stub_impl.h"
}
```

- [ ] **Step 1: Write the test cases**

All tests start with `test_stubs_reset()`; set modeller `AMP_MODELLER_TONEX_ONE` where a call consults the connected type.

- `[tonex]` "get_param_for_change_num: representative CCs": assert the five pinned CC→param mappings above.
- `[tonex]` "adjust: boolean CC 1 -> 0/127 sets param value": CC 1 value 127 → `ESP_OK`, `test_stubs_modify_param_count() == 1`, recorded index `TONEX_PARAM_DELAY_POST`, value `1.0f`. Reset; CC 1 value 0 → recorded value `0.0f`.
- `[tonex]` "adjust: CC 3 (delay model) clamps raw midi value": CC 3 value 127 → recorded index `TONEX_PARAM_DELAY_MODEL`, value `1.0f` (clamped to Max). Reset; CC 3 value 0 → value `0.0f`.
- `[tonex]` "adjust: CC 13 value 64 toggles current state" (Review Focus 4): set the real table value via `tonex_params_get_locked_access(&p); p[TONEX_PARAM_NOISE_GATE_POST].Value = 0.0f; tonex_params_release_locked_access();` then CC 13 value 64 → recorded value `1.0f`. Reset stubs; set `Value = 1.0f` (via locked access again); CC 13 value 64 → recorded value `0.0f`.
- `[tonex]` "adjust: CC 9 tuner on/off": CC 9 value 127 → `ESP_OK`, `test_stubs_tuner_count() == 1`, `test_stubs_get_tuner_state(0) == 1`, `test_stubs_modify_param_count() == 0`. Reset; CC 9 value 0 → tuner state 0.
- `[tonex]` "adjust: CC 10 tap tempo": CC 10 → `ESP_OK`, `test_stubs_tap_tempo_count() == 1`, `test_stubs_modify_param_count() == 0`.
- `[tonex]` "adjust: CC 86/87 preset down/up": CC 86 → `test_stubs_preset_down_count() == 1`; CC 87 → `test_stubs_preset_up_count() == 1`; `test_stubs_modify_param_count() == 0` for both.
- `[tonex]` "adjust: CC 89/90 A/B bank down/up": `test_stubs_ab_bank_down_count() == 1` / `test_stubs_ab_bank_up_count() == 1`; no param change.
- `[tonex]` "adjust: CC 127 preset index boundary" (Review Focus 3): `test_stubs_set_max_presets(100)`. CC 127 value 99 → `test_stubs_preset_index_count() == 1`, `test_stubs_get_preset_index(0) == 99`. Reset stubs, `test_stubs_set_max_presets(100)`; CC 127 value 100 → `test_stubs_preset_index_count() == 0` (still `ESP_OK`).
- `[tonex]` "adjust: unsupported CC -> ESP_FAIL": CC 126 → `ESP_FAIL`, `test_stubs_modify_param_count() == 0`.

- [ ] **Step 2: Build and run**

Run:
```
cmake --build tests/build
ctest --test-dir tests/build --output-on-failure
```
Expected: PASS. Any failure = expected value disagrees with the mapping table — re-read `source/main/midi_helper_tonex.c` and correct the test, never the production code.

- [ ] **Step 3: Commit**

```bash
git add tests/test_midi_tonex.cpp
git commit -m "test: add Tonex MIDI mapping tests"
```

---

### Task 5: Valeton mapping tests (`midi_helper_valeton.c`)

**Files:**
- Modify: `tests/test_midi_valeton.cpp` (replace placeholder)

**Interfaces:**
- Consumes: `stub_impl.h` API (Task 2), real headers `midi_helper_valeton.h`, `usb_comms.h`, `valeton_params.h`.
- Produces: nothing for later tasks (leaf test task).

Pinned values (read from the real table/mapping 2026-12-01):
- `get_param_for_change_num`: CC 0 → `VALETON_PARAM_NR_ENABLE`, CC 1 → `VALETON_PARAM_PRE_ENABLE`, CC 2 → `VALETON_PARAM_DIST_ENABLE`, CC 8 → `VALETON_PARAM_RVB_ENABLE`, CC 10 → `VALETON_PARAM_NR_TYPE`.
- `adjust_param_via_midi`: CC 0 → `VALETON_PARAM_NR_ENABLE` (boolean, Min 0 Max 1); CC 116 → `control_request_preset_down()`; CC 117 → `control_request_preset_up()`; CC 119 → `control_trigger_tap_tempo()`; CC 127 → `control_request_preset_index(midi_value)` only when `midi_value < usb_get_max_presets_for_connected_modeller()`; default (incl. the CC 126 gap) → `ESP_FAIL`.

Include block:

```cpp
#include "catch_amalgamated.hpp"

extern "C" {
#include "esp_types.h"
#include "midi_helper_valeton.h"
#include "usb_comms.h"
#include "valeton_params.h"
#include "stub_impl.h"
}
```

- [ ] **Step 1: Write the test cases**

All tests start with `test_stubs_reset()`; set modeller `AMP_MODELLER_VALETON_GP5` where a call consults the connected type.

- `[valeton]` "get_param_for_change_num: representative CCs": assert the five pinned CC→param mappings.
- `[valeton]` "adjust: boolean CC 0 -> 0/127/64": CC 0 value 127 → recorded index `VALETON_PARAM_NR_ENABLE`, value `1.0f`. Reset; CC 0 value 0 → `0.0f`. Reset; with the table's initial value (0), CC 0 value 64 → `1.0f` (toggle on).
- `[valeton]` "adjust: CC 116/117 preset down/up": `test_stubs_preset_down_count() == 1` / `test_stubs_preset_up_count() == 1`; no param change.
- `[valeton]` "adjust: CC 119 tap tempo": `test_stubs_tap_tempo_count() == 1`; no param change.
- `[valeton]` "adjust: CC 127 preset index boundary" (Review Focus 3): `test_stubs_set_max_presets(100)`. CC 127 value 99 → `test_stubs_preset_index_count() == 1`, index 99. Reset stubs, `test_stubs_set_max_presets(100)`; CC 127 value 100 → `test_stubs_preset_index_count() == 0`.
- `[valeton]` "adjust: unsupported CC (126 gap) -> ESP_FAIL": CC 126 → `ESP_FAIL`, no param change.

- [ ] **Step 2: Build and run**

Run:
```
cmake --build tests/build
ctest --test-dir tests/build --output-on-failure
```
Expected: PASS. Any failure = expected value disagrees with the mapping table — re-read `source/main/midi_helper_valeton.c` and correct the test, never the production code.

- [ ] **Step 3: Commit**

```bash
git add tests/test_midi_valeton.cpp
git commit -m "test: add Valeton MIDI mapping tests"
```

---

### Task 6: CI job + gitignore

**Files:**
- Modify: `.github/workflows/ci.yaml` (add a `tests` job)
- Modify: `.gitignore` (append `tests/build/`)

**Interfaces:**
- Consumes: `tests/check_skin_order.py` (Task 1) and the `tests/` CMake project (Tasks 2-5).
- Produces: CI coverage for everything above.

- [ ] **Step 1: Add the `tests` job to `.github/workflows/ci.yaml`**

Add as a sibling of the existing `extract-config`/`build` jobs (no `needs` — runs in parallel with the build matrix):

```yaml
  tests:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Skin order check
        run: python3 tests/check_skin_order.py
      - name: Host unit tests
        run: |
          cmake -S tests -B tests/build
          cmake --build tests/build
          ctest --test-dir tests/build --output-on-failure
```

- [ ] **Step 2: Append `tests/build/` to the root `.gitignore`**

- [ ] **Step 3: Verify**

Run the local equivalents of both CI steps and confirm they pass:
```
python3 tests/check_skin_order.py
cmake -S tests -B tests/build && cmake --build tests/build && ctest --test-dir tests/build --output-on-failure
```
Validate the workflow YAML parses: `python3 -c "import yaml,sys; yaml.safe_load(open('.github/workflows/ci.yaml'))"` (if PyYAML is unavailable, `ruby -ryaml -e "YAML.load_file('.github/workflows/ci.yaml')"` or a careful `git diff` review). The GitHub run itself is the final verification — note in the commit message that the job is new.

- [ ] **Step 4: Commit**

```bash
git add .github/workflows/ci.yaml .gitignore
git commit -m "ci: add host tests job (skin order check + Catch2 unit tests)"
```