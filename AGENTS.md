# AGENTS.md

Guidance for AI agents (and developers) working in this repository.

## Project Overview

**Tonex Controller** is an open-source firmware project that turns a low-cost
Espressif ESP32-S3 (or ESP32-P4) development board into a MIDI controller and
display interface for amp-modeling pedals:

- IK Multimedia **Tonex One**, **Tonex One Plus**, **Tonex Plug** (and the
  bigger "Tonex pedal") — bridged over USB host, since the Tonex One has no
  native MIDI
- **Valeton GP5** — over USB host or MIDI

It lets the user select presets (and, on full-UI platforms, edit all pedal
parameters/effects) via touch screen, wired footswitches (up to 16, plus
effect/parameter toggles), Bluetooth MIDI (client *and* server modes), serial
MIDI, or a WiFi web configuration UI.

- **Language:** C (ESP-IDF, FreeRTOS)
- **Graphics:** LVGL 8.3 (LVGL Designer-generated UI code)
- **License:** Apache 2.0 (see `LICENSE`). Not endorsed by IK Multimedia;
  TONEX is an IK Multimedia trademark, Valeton a Changsha Hotone trademark.
  The README contains a "Code Use Notice" requiring attribution from anyone
  shipping commercial products derived from this project — preserve it.
- **Author:** Greg Smith (see file headers). Active upstream is
  `github.com/Builty/TonexOneController`; this repo (`briangann`) is a fork
  that receives merges from it.

## Repository Layout

```
.
├── source/                     # THE ESP-IDF PROJECT ROOT (CMake project lives here, not at repo root)
│   ├── CMakeLists.txt          # project(TonexController); flashes "skins" partition on full-UI platforms
│   ├── CMakePresets.json       # one configurePreset per hardware variant (WS43B, PirateMini, JC4880P4, ...)
│   ├── sdkconfig.defaults      # base config (BT, LVGL, USB host, LWIP, ...)
│   ├── sdkconfig.<variant>     # per-variant config: platform choice, PSRAM/flash mode, display driver
│   ├── partitions*.csv         # partition tables: default, 8MB, 16MB, 16MB_P4, zero (no display)
│   ├── main/                   # the application component (everything is in one component)
│   │   ├── CMakeLists.txt      # source list + per-resolution ui_generated_* source blocks; -Werror
│   │   ├── Kconfig.projbuild   # TONEX_CONTROLLER_HARDWARE_PLATFORM choice + feature options
│   │   ├── idf_component.yml   # deps: LVGL ~8.3, esp_lcd panel/touch drivers, esp_hosted (P4 only)
│   │   ├── main.c              # app_main: config → I2C → params → control → platform → display →
│   │   │                       #   footswitches → BT MIDI → serial MIDI → USB → WiFi config
│   │   ├── control.c/.h        # coordinator task; NVS config items (CONFIG_ITEM_*)
│   │   ├── display.c/.h        # display task; LVGL porting, frame buffer, touch
│   │   ├── display_tonex.c     # Tonex pedal UI screens (params, effects, skins, text)
│   │   ├── display_valeton.c   # Valeton GP5 UI screens
│   │   ├── footswitches.c      # footswitch/task handling; GPIO + I2C IO expanders
│   │   ├── midi_control.c      # Bluetooth MIDI client/server (M-Vave Chocolate etc.)
│   │   ├── midi_serial.c       # UART MIDI in/out + MIDI thru
│   │   ├── midi_helper*.c      # MIDI CC/program ↔ pedal command mapping (generic, tonex, valeton)
│   │   ├── usb_comms.c         # USB host comms task, class-driver dispatch
│   │   ├── usb_tonex*.c        # per-pedal USB protocols: usb_tonex.c, usb_tonex_one.c,
│   │   │                       #   usb_tonex_one_plus.c, usb_tonex_plug.c, usb_tonex_common.c
│   │   ├── usb_valeton_gp5.c   # Valeton GP5 USB protocol
│   │   ├── usb_midi_device.c   # USB MIDI *device* (controller as MIDI device on USB)
│   │   ├── tonex_params.c/.h   # Tonex parameter model (presets, effects, CC mapping)
│   │   ├── valeton_params.c/.h # Valeton GP5 parameter model
│   │   ├── wifi_config.c       # WiFi AP + embedded web configuration server
│   │   ├── web/                # web UI assets, EMBED_FILES'd into the binary
│   │   ├── leds.c/.h           # WS2812/SK6812 status LEDs
│   │   ├── CH422G.c, SX1509.c, CH32V003.c, LP5562.c  # I2C IO-expander / LED-driver / MCU helpers
│   │   ├── ws_io_extension.c   # Waveshare IO-expansion board support
│   │   ├── platform_*.c        # one per hardware platform (see below); platform_common.h is the API
│   │   ├── ui_generated_*/     # LVGL Designer-generated UI code per screen resolution
│   │   │                       #   128x128, 240x280port, 280x240land, 320x170land, 480x320land, 800x480land
│   │   └── C6_firmware/        # ESP32-C6 network-adapter firmware (JC4880P4 platform only)
│   ├── components/             # LOCAL component copies (not fetched from registry):
│   │   │                       #   espressif__usb (patched local copy!), lvgl__lvgl,
│   │   │                       #   usb_host_midi, esp_lcd_touch_cst328, esp_lcd_touch_ft6336,
│   │   │                       #   espressif__esp_lcd_gc9107, espressif__usb_host_cdc_acm
│   └── skin_images/            # amp/pedal skin images: 16bit/ and 16bitswapped/ .bin + build_skins.py
├── ui_design_*/                # LVGL Designer .eez-project files per resolution (source of ui_generated_*)
├── skins_png/                  # raw PNG assets for skins
├── HardwarePlatform_*.md       # per-platform wiring/build documentation (one file per board)
├── HardwarePlatforms.md        # index of supported platforms
├── README.md                   # main project documentation (features, usage, release notes)
├── FirmwareDevelopment.md      # dev workflow: tasks, menuconfig, USB/Wireshark capture, debug logs
├── FirmwareUploading.md        # how to flash prebuilt and custom firmware
├── WebConfiguration.md         # the WiFi web config UI and its options
├── MidiCommands.md             # MIDI command reference (CCs, programs, sysex)
├── TaskList.md                 # open work items
├── build_all.bat               # PowerShell script: clean+build ALL variants (Windows, hard-coded IDF path)
├── build_distrib/              # distribution build tooling: batch_build.py, build_distrib.py,
│                               #   template_cust_partition*/ (custom partition table templates)
├── Releases/                   # PREBUILT firmware per release (V1.0.0.2 … V2.5.0.2, beta/, special/)
├── locator/                    # WPF C# PC tool (TonexControllerLocator) — companion, not part of firmware
├── minimidi/                   # reference BLE-MIDI implementation — reference code, not built
├── datasheets/                 # LCD/touch/expander datasheets
└── .github/workflows/ci.yaml   # CI: builds EVERY CMakePresets entry (ESP-IDF v6.0.2)
```

## Architecture Notes

### Task model (FreeRTOS)
- The **control task** (`control.c`) is the coordinator for everything else;
  it also owns the NVS-backed user configuration (`CONFIG_ITEM_*` in
  `control.h`, read/written via `control_get_config_item_*` /
  `control_set_config_item_*`).
- **Display task** (`display.c`): LVGL rendering, touch input, frame buffer
  management (double-FB or bounce-buffer per `EXAMPLE_*` Kconfig options).
- **Footswitch task** (`footswitches.c`): GPIO and I2C IO-expander inputs.
- **MIDI tasks**: `midi_control.c` (Bluetooth), `midi_serial.c` (UART).
- **USB tasks**: `usb_comms.c` comms task + USB host daemon/class tasks.
- **WiFi task**: `wifi_config.c` web-config AP/server.
- Task priorities are centralized in `main/task_priorities.h`.
- I2C: two master buses (`I2C_MASTER_NUM_1/2`, pins from sdkconfig), shared
  via `I2CMutex_1/2` created in `app_main`. Always take the bus mutex around
  I2C traffic; `main.c` also contains a stuck-SDA bus reset routine.

### Platform abstraction
- Hardware selection is a Kconfig `choice`
  (`TONEX_CONTROLLER_HARDWARE_PLATFORM` in `main/Kconfig.projbuild`), baked
  in via each variant's `sdkconfig.<variant>` file.
- Each platform has a `main/platform_<name>.c` implementing the small API in
  `main/platform_common.h`: `platform_init()` (display controller, touch,
  footswitch pins, LEDs), plus touch/flush-area/gesture adjustment helpers.
- Platform files are large because each board's display/touch/IO wiring
  differs; they are selected purely by Kconfig at build time (all of them
  are compiled into the component — keep unused symbols
  `__attribute__((unused))`).
- Display tiers (Kconfig booleans): `HAS_DISPLAY`, `HAS_TOUCH`,
  `DISPLAY_SMALL`, `DISPLAY_FULL_UI`, `DISPLAY_EFFECT_ICONS`. Full-UI
  platforms get the LVGL Designer UI + skins partition; small displays show
  preset name/number (and optionally effect icons); "zero" platforms have no
  display at all (`partitions_zero.csv`).

### Pedal protocols
- **USB host** (the primary path): one module per pedal model
  (`usb_tonex_one.c`, `usb_tonex_one_plus.c`, `usb_tonex_plug.c`,
  `usb_valeton_gp5.c`) with shared code in `usb_tonex_common.c`. Protocol
  details were reverse-engineered; `MidiCommands.md` documents the MIDI side.
- **MIDI** (BT client/server + serial): `midi_helper*.c` map standard
  program changes and CCs to pedal commands.
- Parameter models (`tonex_params.c`, `valeton_params.c`) are the single
  source of truth for preset/effect/parameter layout used by both the UI and
  the MIDI/USB layers.

### Skins (full-UI platforms)
- Amp/pedal skin images live in a dedicated `skins` flash partition, read by
  LVGL via its POSIX FS layer.
- `source/skin_images/16bit/build_skins.py` concatenates the per-skin `.bin`
  files into `skins.bin`; **the file order in the script must match the
  `AMP_SKIN_*`/`PEDAL_SKIN_*` enum order in the controller code.**
- Two byte-order variants exist: `16bit/` (e.g. Waveshare 4.3B/4.3C/7B,
  JC4880P4) and `16bitswapped/` (Waveshare 3.5B, JC3248W535, Pirate Max V2)
  — the project CMakeLists picks the right image per platform.
- `skin_images/16bit/skins_minimal.bin` is used by the 4.3-devonly variant.

### UI code
- `main/ui_generated_<res>/` is **generated by LVGL Designer** from the
  `.eez-project` files in the root `ui_design_<res>/` folders. Do not
  hand-edit generated files; change the `.eez-project` and regenerate, then
  add any new files to `main/CMakeLists.txt` (the per-resolution
  `target_sources` blocks).
- `main/web/` is the embedded web-config UI, pulled in via `EMBED_FILES` in
  `main/CMakeLists.txt` — new web assets must be added there.

## Build System

- **Project root for ESP-IDF is `source/`**, not the repo root.
- **ESP-IDF version:** v5.5+ required (`idf_component.yml` says `idf: >=5.5`);
  CI builds with **v6.0.2**. VS Code + Espressif ESP-IDF extension is the
  normal dev setup (open `source/`).
- Each hardware variant = a **CMake preset** (`source/CMakePresets.json`)
  naming its `SDKCONFIG_DEFAULTS` (`sdkconfig.defaults;sdkconfig.<variant>`)
  and its own `binaryDir` (`build_<variant>`), so dev and prod builds coexist.
- Build one variant:

  ```sh
  cd source
  idf.py -G "preset=WS43B" build        # or: cmake --preset WS43B && idf.py -B build_ws43b build
  ```

  (equivalently set `SDKCONFIG_DEFAULTS`/`SDKCONFIG`/`IDF_TARGET` manually as
  the preset does).
- Build **all** variants: `build_all.bat` (Windows PowerShell, has a
  hard-coded `$IdfExportPath` that must be fixed per machine) or
  `build_distrib/batch_build.py` (finds the Espressif EIM PowerShell profile
  automatically, parallel builds).
- **CI (`.github/workflows/ci.yaml`) builds every preset** on
  push/PR to `main` (ESP-IDF v6.0.2, ccache). Any change must compile for
  **all** platforms — including the ESP32-P4 `JC4880P4` preset.
- The `main` component compiles with **`-Werror`** — warnings fail the build.
- `managed_components/`, `build_*/`, `sdkconfig`, `dependencies.lock`,
  `.component_hash` are git-ignored build outputs.

## Adding a New Hardware Platform

Checklist (existing platforms are the templates):

1. `main/Kconfig.projbuild` — add a `config TONEX_CONTROLLER_HARDWARE_PLATFORM_<NAME>` to the choice.
2. `source/sdkconfig.<name>` — new file: platform choice, display/touch/footswitch/LED options, PSRAM/flash mode, display controller driver, partition table, I2C pins.
3. `source/CMakePresets.json` — new configurePreset with `binaryDir` `build_<name>` (CI picks it up automatically).
4. `source/.gitignore` — add the new `build_<name>/` directory.
5. `main/platform_<name>.c` — implement `platform_common.h` API (display init, touch, footswitch pins, LEDs, coordinate adjustments).
6. `main/CMakeLists.txt` — add `platform_<name>.c` to the `SRCS` list; if it's a full-UI platform, wire it into the correct `ui_generated_*` block and the skins-partition logic in the project-level `CMakeLists.txt`.
7. `HardwarePlatform_<name>.md` — wiring/build documentation, linked from `HardwarePlatforms.md`.
8. If it ships as a prebuilt product, a Pirate-style sdkconfig variant may be needed too (see `sdkconfig.pirate*`).

## Conventions & Pitfalls

- **Code style:** plain C, 4-space indent, function headers use the
  `NAME/DESCRIPTION/PARAMETERS/RETURN/NOTES` comment-block template. All
  source files carry the Apache 2.0 copyright header — keep it on new files
  and preserve the original author line on modified ones.
- **Cross-platform symbols:** since all `platform_*.c` and pedal modules
  compile together, platform-specific globals/functions are marked
  `__attribute__((unused))` rather than `#ifdef`'d out.
- **Local component copies:** `source/components/espressif__usb` is a
  **patched local copy** of the Espressif USB host component (patched to
  retry USB hub device connect failures — recent work). Do not replace it
  with a registry dependency without re-applying the patch; same caution for
  the other vendored components.
- **Skin order:** `build_skins.py` file list order == skin enum order in
  code; reordering one without the other breaks skins silently.
- **P4 differences:** `JC4880P4` targets `esp32p4` and uses
  `esp_hosted` + `esp_wifi_remote` (WiFi on an ESP32-C6, firmware embedded
  from `main/C6_firmware/`); it also uses `partitions_16MB_P4.csv`.
- **Config items:** user settings are NVS `CONFIG_ITEM_*` entries managed in
  `control.c`; the web UI (`wifi_config.c` + `main/web/`) is the other face
  of the same items. When adding a setting, update both.
- **Debugging:** extensive serial logging on the UART TX pin (115200 baud,
  3.3V TTL) — see `FirmwareDevelopment.md` for wiring; recent commits added
  optional on-LCD debug logging on 4.3"/3.5" displays enabled by build
  defines. USB protocol work is done with Wireshark USBPcap captures
  (documented in `FirmwareDevelopment.md`).
- **Releases/:** prebuilt firmware is committed per release; distribution
  packaging uses `build_distrib/`. Don't commit fresh `build_*/` output.
- **Upstream merges:** this fork merges from `Builty/TonexOneController`;
  when resolving merge conflicts, prefer keeping both the fork's local
  component patches and upstream feature work.

## Documentation Map

| Topic | File |
|---|---|
| Features, usage, release notes | `README.md` |
| Supported boards + wiring index | `HardwarePlatforms.md`, `HardwarePlatform_*.md` |
| Dev workflow, tasks, debug logs, USB capture | `FirmwareDevelopment.md` |
| Flashing firmware | `FirmwareUploading.md` |
| Web config UI options | `WebConfiguration.md` |
| MIDI command reference | `MidiCommands.md` |
| Open work items | `TaskList.md` |
| Per-platform build config | `source/sdkconfig.*` + `source/CMakePresets.json` |