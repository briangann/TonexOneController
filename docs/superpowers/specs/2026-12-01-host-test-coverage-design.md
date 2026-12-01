# Design: Host-side test coverage for the Tonex Controller

Date: 2026-12-01
Status: proposed

## Intent and why

The repository has no tests of its own code: CI (`.github/workflows/ci.yaml`)
only builds every hardware variant with `-Werror`. Quality today relies on
strict compilation plus physical hardware (Wireshark USBPcap captures, dev
bench). This design adds a host-side test foundation that runs in CI without
ESP-IDF and without hardware, covering the two highest-value, lowest-cost
gaps identified in the coverage review:

1. **Skin order check** — the file order in `build_skins.py` must match
   `enum Skins` in `control.h`, or skins break *silently* on full-UI
   platforms (documented pitfall in AGENTS.md).
2. **MIDI mapping layer** — `midi_helper*.c` (MIDI CC / program change ↔
   pedal command mapping) and the `tonex_params` / `valeton_params`
   parameter tables it depends on.

## Goals

- `tests/` at the repo root: standalone CMake project, no ESP-IDF
  required to build or run. One vendored dependency: Catch2 v3
  amalgamated (BSL-1.0).
- Tests compile the **real** production sources (no logic copy-pasted into
  tests — a build-time mechanical copy is used only for include
  resolution, see "How the real sources compile on the host").
- Catch2 v3 as the test framework: vendored amalgamated header + source,
  CTest integration. In-repo precedent: the vendored
  `espressif__usb_host_cdc_acm` component's `host_test` uses
  `espressif/catch2 ^3.4.0`.
- Python skin-order check script (stdlib only).
- A `tests` job in `.github/workflows/ci.yaml`, running in parallel with the
  build matrix, no ESP-IDF action.

## Non-goals

- The patched `espressif__usb` local component (USB hub reconnect retry):
  testing it requires mocking the USB host stack — a separate, larger
  project. Deferred.
- On-target testing (`idf.py unittest`), hardware-in-the-loop.
- Coverage of display/UI, footswitch, Bluetooth, WiFi, or USB protocol code.
- Chasing a coverage percentage — the first batch targets behavior.

## Anti-goals

- No production code changes to make code testable. The five target sources
  already expose small function APIs; if a source cannot compile on the
  host as-is, that is a reportable finding, not a reason to patch
  production code.

## Constraints

- Production code builds with `-Werror`; the test harness should also
  compile cleanly.
- CI must not require ESP-IDF (keeps the tests job fast and independent of
  the build matrix).
- Repo conventions: plain C, 4-space indent, Apache 2.0 copyright header on
  new source files, `NAME/DESCRIPTION/PARAMETERS/RETURN/NOTES` comment
  blocks on functions.
- Real sources under test (all in `source/main/`):
  `midi_helper.c`, `midi_helper_tonex.c`, `midi_helper_valeton.c`,
  `tonex_params.c`, `valeton_params.c`.

## Approaches

1. **Standalone CMake host-test project + Catch2 (chosen).** A `tests/`
   CMake project compiles the real `source/main/*.c` files against stub
   headers (`tests/stubs/`) and provides recording/configurable stub
   implementations for the `usb_comms` and `control` boundary functions.
   Tests are Catch2 v3 (vendored amalgamated files), run on any machine
   with a C++ compiler + CMake; no ESP-IDF. Catch2 is the mainstream
   maintainability pick: self-registering tests, matchers, first-class
   CTest, and no runner/assert-macro code to maintain. The test code
   being C++ is the only concession to the project's plain-C convention;
   the production code under test stays C.
2. **Standalone CMake + hand-rolled runner.** Zero dependencies, but the
   runner and assert macros become permanent maintenance, and this suite
   is mostly table-driven tests, where a framework's matchers read more
   cleanly. Rejected on maintainability grounds.
3. **ESP-IDF `host_test` component pattern** (as used by the vendored
   `espressif__usb_host_cdc_acm` component). Designed for components inside
   an IDF project with their own CMakeLists; our target is bare application
   code in `source/main/`, and the pattern drags in the IDF toolchain.
   Rejected.

## Design

### How the real sources compile on the host (verified)

The C preprocessor resolves `#include "header.h"` by searching the
directory containing the `.c` file being compiled *before* any `-I`
directory. The real sources live in `source/main/`, which contains the
heavy headers `display.h` (LVGL), `main.h`, and `usb_tonex_one.h` — so
those real headers would always beat any stub, no matter how the `-I`
paths are ordered. Compiling the sources in place therefore cannot work.

The fix (empirically verified with Apple clang and gcc): reference the five
real sources from a **header-free staging directory** and compile them
there. The test CMake project copies the five `.c` files into its build
tree at build time (a mechanical copy, refreshed whenever a source changes
— not a hand-maintained logic copy) and compiles the staged copies with
`-I tests/stubs -I source/main`. From that header-free directory:

- `#include "display.h"` / `"main.h"` / `"usb_tonex_one.h"` and all
  ESP-IDF headers resolve to the stubs in `tests/stubs/`.
- `#include "control.h"` / `"usb_comms.h"` / `"tonex_params.h"` /
  `"valeton_params.h"` / `"midi_helper*.h"` resolve to the real,
  self-contained headers in `source/main/` (verified: zero `#include`s
  each).

Symlinks were also verified to work, but a build-time copy is used for
Windows compatibility (git does not materialize symlinks by default) and
to avoid the compiler's symlink-resolution subtleties.

### Test language: C++ tests, C production code

Catch2 is a C++ framework, so the test TUs are C++ (written in plain-C
style). The production sources under test still compile as C, unchanged.
The linkage boundary is handled explicitly:

- The real project headers are self-contained (zero `#include`s), so each
  test TU includes them inside `extern "C" { ... }` blocks; the declared
  C linkage then matches the definitions in the C-compiled objects.
- The stub headers are plain C (included by both the C production TUs and
  the C++ test TUs), so they must stay free of C++ syntax.
- The stub recording/config API (`stub_impl.h`) is a C header, likewise
  included in `extern "C"` blocks from the tests.

### Layout

```
tests/
├── check_skin_order.py      # skin order check (Python 3, stdlib only)
├── CMakeLists.txt           # standalone project; CTest
├── third_party/catch2/      # vendored Catch v3.5.2 amalgamated (BSL-1.0)
│   ├── catch_amalgamated.hpp    #   all declarations; included by test TUs
│   └── catch_amalgamated.cpp    #   full implementation; compiled once
├── stubs/                   # stub headers (shadow the heavy project + ESP-IDF headers)
│   ├── esp_log.h            #   ESP_LOG* / ESP_LOG_BUFFER_HEX -> no-ops
│   ├── esp_check.h          #   (near-empty)
│   ├── sdkconfig.h          #   CONFIG_* defines the sources use
│   ├── freertos/FreeRTOS.h  #   base types (pdTRUE, TickType_t, ...)
│   ├── freertos/task.h
│   ├── freertos/semphr.h    #   xSemaphoreTake/Give -> trivial, always succeeds
│   ├── nvs_flash.h          #   (empty)
│   ├── esp_vfs.h            #   (empty)
│   ├── esp_vfs_fat.h        #   (empty)
│   ├── esp_ota_ops.h        #   (empty)
│   ├── usb/usb_host.h       #   (empty)
│   ├── usb/cdc_acm_host.h   #   (empty)
│   ├── main.h               #   DEBUG_LOG_MIDI -> empty; other decls as needed
│   ├── display.h            #   (minimal)
│   └── usb_tonex_one.h      #   (minimal)
├── stub_impl.h              # C API for the recording/configurable stubs
├── stub_impl.c              # recording + configurable stubs (below)
├── test_midi_helper.cpp     # dispatcher tests (C++ TU, plain-C style)
├── test_midi_tonex.cpp      # Tonex mapping tests
└── test_midi_valeton.cpp    # Valeton mapping tests
```

Real project headers (`control.h`, `usb_comms.h`, `tonex_params.h`,
`valeton_params.h`, `midi_helper*.h`) are used as-is; only ESP-IDF and a few
heavy project headers (`main.h`, `display.h`, `usb_tonex_one.h`) are
shadowed by stubs.

### Stub strategy

- **Boundary stubs** (in `stub_impl.c`), each configurable and/or
  recording, reset between tests:
  - `usb_get_connected_modeller_type()` — configurable; this is what lets
    routing tests exercise both the Tonex and Valeton branches.
  - `usb_get_max_presets_for_connected_modeller()` — configurable.
  - `usb_modify_parameter(index, value)` — records (index, value).
  - `usb_load_preset_to_slot_a/b(preset)` — records.
  - `control_get_pc_map()` — configurable array.
  - `control_request_preset_index/up/down`, `control_request_tuner`,
    `control_request_ab_bank_up/down`, `control_trigger_tap_tempo` —
    records.
  - `control_get_current_preset_index()` — configurable.
- **Real parameter tables**: the real `tonex_params.c` /
  `valeton_params.c` are compiled in, so min/max and clamp behavior comes
  from the actual tables — stubs do not fake them. Their only non-trivial
  host dependency is a FreeRTOS mutex (`ParamMutex` via
  `xSemaphoreTake/Give`), stubbed as trivial always-succeed (tests are
  single-threaded; real mutex behavior is out of scope).
- The exact stub header contents are determined at implementation time:
  start from the sources' include lists and add whatever the compiler
  reports.

### What gets tested (first batch)

**Skin order — `check_skin_order.py`**

- Parse `enum Skins` order from `source/main/control.h`.
- Parse the `files` list from `source/skin_images/16bit/build_skins.py` and
  `source/skin_images/16bitswapped/build_skins.py`; each entry carries its
  enum name in a trailing comment.
- Assert identical order and identical set (`SKIN_MAX` excluded). On
  mismatch, print a side-by-side diff and exit non-zero.

**`midi_helper.c` (dispatcher)**

- `midi_helper_boolean_midi_to_float`: 127 → 1.0, 0 → 0.0, 64 → 0.0.
- `midi_helper_scale_midi_to_float`: with a Tonex modeller connected and a
  parameter with a known table range: 0 → min, 127 → max, midpoint scales
  linearly; with the GP5 connected, the Valeton table is used; an
  out-of-range parameter index → 0.0.
- `midi_helper_adjust_param_via_midi` /
  `midi_helper_get_param_for_change_num`: route to the Tonex path for every
  Tonex modeller type, to the Valeton path for `AMP_MODELLER_VALETON_GP5`
  (asserted via recorded side effects / return values).
- `midi_helper_process_incoming_data`:
  - length < 2 → returns 0.
  - Program change on the configured channel →
    `control_request_preset_index` called with the pc-map value.
  - Program change on the wrong channel → no preset request.
  - CC with `enable_CC` on the correct channel → parameter adjusted
    (recorded).
  - CC with `enable_CC` = 0 → nothing recorded.
  - Multiple CC pairs appended in one buffer → all processed.
  - USB-MIDI timestamp/header byte (0b10xxxxxx) is skipped.
  - Unknown command → processing continues (returns 1).

**`midi_helper_tonex.c` (Tonex mapping)**

- `midi_helper_tonex_get_param_for_change_num`: representative CCs
  (preset, tuner, effect on/off, parameter adjust) return the expected
  parameter index.
- `midi_helper_tonex_adjust_param_via_midi`:
  - parameter-adjust CC → `usb_modify_parameter` called with the clamped
    value.
  - effect-toggle CC with values 0 / 127 / 64 → correct effect parameter
    value in each case.
  - preset up / down / index CCs → recorded `control_request_*`.
  - tap-tempo CC → `control_trigger_tap_tempo`.
  - tuner CC → `control_request_tuner`.

**`midi_helper_valeton.c` (Valeton mapping)** — the same representative set
for the GP5, including the 64-toggle boolean handling
(`valeton_boolean_midi_toggle`).

The exact CC numbers and expected values are read from the mapping tables at
implementation time; the tables are the source of truth and tests assert a
representative subset, not every entry.

### CI

New `tests` job in `.github/workflows/ci.yaml` (no `needs`, runs in parallel
with the build matrix):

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

Plus a `tests/build/` entry in the repo-root `.gitignore`.

## Left to the builder

- Exact stub header contents (add whatever the compiler reports for the
  five real sources).
- The representative CC test set and expected values (from the mapping
  tables).
- CTest wiring details (single test executable; one TU defines
  `CATCH_CONFIG_MAIN` before including the amalgamated header to provide
  `main()`).
- Keeping production code untouched; if a real source fails to compile on
  the host, report it rather than patching production code.