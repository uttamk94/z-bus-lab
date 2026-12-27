# 08 — Configuration, build pattern, partitions, PSRAM, console

## Build pattern (why modules attach sources to the `app` target)

Root `CMakeLists.txt` does `find_package(Zephyr)`, then
`add_subdirectory(...)` for every module. Each module `CMakeLists.txt`
follows one pattern:

```cmake
zephyr_include_directories(include)     # public headers, visible app-wide
if(CONFIG_APP_X)
    target_sources(app PRIVATE src/X.cpp)
endif()
```

Plain `zephyr_library()` in app subdirectories does **not** work here:
in Zephyr "application mode" such libraries are not added to the final
link (confirmed by failed link with undefined `zb::Thread` symbols).
Attaching sources to the `app` target directly is the supported pattern
and keeps per-module Kconfig gating (`CONFIG_APP_*` in each module's
`Kconfig`, sourced from the root app `Kconfig`).

## `prj.conf` organization

Grouped with one-line reasons (full file in the repo root of the app):

- **C++**: `CONFIG_CPP`, `CONFIG_STD_CPP17` (not the C++11 default),
  `CONFIG_REQUIRES_FULL_LIBCPP` (full libstdc++ — needed for `<iostream>`),
  `CONFIG_CPP_EXCEPTIONS` + `CONFIG_CPP_RTTI` (throw/catch, `dynamic_cast`)
- **C library**: `CONFIG_NEWLIB_LIBC` — *required* with full libstdc++:
  `basic_file` needs `read/write/lseek/fstat/open/close`, which picolibc
  does not provide (link errors otherwise)
- **Logging**: `CONFIG_LOG` + UART backend, default level INF,
  `CONFIG_CBPRINTF_FP_SUPPORT` (float args in logs),
  `CONFIG_LOG_THREAD_ID_PREFIX` (thread name on every line)
- **Shell**: `CONFIG_SHELL` (serial backend auto-selected from the
  `zephyr,shell-uart` chosen node)
- **Kernel**: `CONFIG_THREAD_NAME` (names used by the log prefix)
- **Sensors**: `CONFIG_SENSOR`, `CONFIG_BMI160` (+ trigger-none),
  `CONFIG_APP_BMI160/BMI280/MAX30105`, debug shells `CONFIG_I2C_SHELL`,
  `CONFIG_GPIO_SHELL`
- **Services/PSRAM**: `CONFIG_ESP_SPIRAM` + `CONFIG_SPIRAM_MODE_OCT`
  (8 MiB octal PSRAM, auto-sized from DT), `CONFIG_APP_BUS/POLL/FILTER/DSP`
- **App modules**: `CONFIG_APP_PLATFORM/LOG/SHELL`

## Flash partitions (implemented in the board overlay)

Stock board config partitions only the first 4 MiB of an 8 MiB declared
flash; the overlay deletes all stock partition nodes
(`/delete-node/ &label;`) and defines the agreed 16 MiB map
(match the table in the top-level README — mcuboot 128 KiB, two 3 MiB
app slots for MCUboot A/B OTA, 64 KiB scratch, 512 KiB littlefs,
256 KiB raw NVS, 5.5 MiB NV database, 512 KiB coredump, 3 MiB log ring,
64 KiB spare; no factory partition, no settings partition).
`flash0` reg is raised to 16 MiB (the detected physical size). The
`coredump`/`image-*` labels are the ones Zephyr subsystems look up by
name; `littlefs`/`nvs`/`nv`/`log` labels are for our Phase 3+ code via
`FIXED_PARTITION_ID`.

## PSRAM

The module on this board has embedded 8 MiB octal PSRAM (esptool:
`Embedded PSRAM 8MB`). Zephyr's stock `wroom_n8` config assumes none
(`psram0 size = 0`). Enabling is three pieces, all in place:

1. DT: `&psram0 { size = <DT_SIZE_M(8)>; };` in the overlay
2. Kconfig: `CONFIG_ESP_SPIRAM=y`, `CONFIG_SPIRAM_MODE_OCT=y`
   (type `ESPPSRAM64` auto-selected by size)
3. Allocation: `shared_multi_heap_alloc(SMH_REG_ATTR_EXTERNAL, …)`
   (the Zephyr ESP PSRAM shared-multi-heap region, 1 MiB default heap)

Boot proof: `esp_psram: Found 8MB PSRAM device … SPI SRAM memory test OK`.
The frame pool (chapter 06) allocates from it, falling back to DRAM
`new[]` if allocation fails.

## Console choice: UART0 via CH340 (and why native USB was abandoned)

The board has two USB-C ports: native USB Serial/JTAG (ESP32-S3
GPIO19/20, device `303a:1001`) and a UART port through a CH340 bridge
to UART0 (`/dev/ttyUSB0`). The project originally used native USB for
console/shell, but during Phase 2 the application crash-looped (stack
`App` lifetime bug, chapter 01) — every watchdog reset tore the native
USB connection down, host writes timed out, and even ROM download mode
couldn't sync reliably. Flashing recovered only via the UART port,
whose bridge chip and ROM UART bootloader work regardless of app state.

The overlay therefore sets `zephyr,console`/`zephyr,shell-uart` to
`&uart0` explicitly: flash, logs, and shell all live on the bridge-chip
path now, which is also the more robust day-to-day development setup.
