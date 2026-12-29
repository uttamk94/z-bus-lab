# z-bus-lab documentation

A file-by-file manual for this codebase: what each file does, why it was
written that way, and what has actually been verified on hardware.
Read in order — each chapter builds on the previous one.

| Chapter | Covers |
|---|---|
| [01-main-and-app.md](01-main-and-app.md) | `src/main.cpp`, `src/App.h/.cpp` — entry point and orchestration |
| [02-interfaces.md](02-interfaces.md) | `modules/interfaces/` — the contracts everything compiles against |
| [03-platform.md](03-platform.md) | `modules/platform/` — Thread/Mutex/MsgQ/Timer/I2c/Pool wrappers |
| [04-logging.md](04-logging.md) | `modules/log/Log.*` — universal Log API, levels, thread prefix |
| [05-drivers.md](05-drivers.md) | `modules/drivers/` — BMI160, BMI280, MAX30105 |
| [06-data-pipeline.md](06-data-pipeline.md) | `services/bus`, `services/poll`, `services/filter`, `dsp/Avg` |
| [07-stubs-and-shell.md](07-stubs-and-shell.md) | `storage/`, `ble/`, `wifi/`, `log/Dump`, `shell/` |
| [08-config-build-partitions.md](08-config-build-partitions.md) | CMake/Kconfig/prj.conf pattern, partitions, PSRAM, console choice |
| [09-architecture-diagrams.md](09-architecture-diagrams.md) | High-level, component/dependency, data-flow and startup diagrams; threading model; memory maps |
| [10-log-storage.md](10-log-storage.md) | Persistent log ring: FCB backend capture (kernel+app), entry format, shell readback, wear math |
| [11-ble.md](11-ble.md) | BLE peripheral: init/advertising/connection/Just Works pairing, `btset` bonding partition, DIS/BAS + custom data/log services, MTU lessons |

The project-wide plan (requirements, phases, resume point) lives in the
`z-bus-lab-plan` skill, not here. This folder documents the code as built.

## Conventions used throughout the code

- Headers are `.h`, implementations `.cpp`; `#pragma once`.
- Documentation is **in headers only**: one short `/** @brief ... */` line
  per class/function. `.cpp` files have no doc comments.
- Identifiers are short: <32 chars hard limit, <16 preferred (shorter log
  lines, smaller symbol/RTTI strings). Zephyr/third-party names exempt.
- Modules depend only on `interfaces/` + `platform/` public headers —
  never on another module's `.cpp` or private headers.
- Shell handlers are **classes, not free functions** (one per area in
  `shell/Cmd.h`, `ZbRoot` for the `zb` root); all shell/test code lives
  in `modules/shell/` only.
- Interactive/background shell modes (e.g. `hc04 watch`) must be
  stoppable from the shell itself via a stop subcommand — never rely on
  Ctrl+C (device: cancels input line only; host: can kill the monitor,
  whose exit key is Ctrl+]). See chapter 07.
- BT callbacks run on the BT RX thread: keep them light, defer work to
  worker threads, and mind stack sizes (`BT_RX_STACK_SIZE=4096`,
  workqueue 4096 — defaults overflow with logging/crypto/settings
  chains). Initiate MTU exchange with a real params callback (never
  `NULL`); cap notify payloads to MTU−3. See chapter 11.
- Documentation ships with code: every module implementation/change updates
  the matching chapter in this folder, the top-level README status/structure
  lines, and the project skill — in the same change, never afterwards.

## Build / flash / monitor

From the workspace root (`~/zephyrproject`), with `~/zephyr-env` activated:

```sh
west build -p always -b esp32s3_devkitc/esp32s3/procpu z-bus-lab
west flash
west espressif monitor
west build -t footprint        # RAM/ROM reports -> build/ram.json, build/rom.json
```

Use the board's **UART USB-C port** (CH340 bridge, `/dev/ttyUSB0`) for both
flash and monitor — console/shell are on UART0 (see chapter 08 for why the
native USB port was abandoned).

## Status at a glance

| Area | Code | Verified on hardware |
|---|---|---|
| Phase 0 skeleton (App, platform, logging, shell) | Done | ✅ boot, logs, shell (self-test retained only as fallback path) |
| Phase 1 drivers (BMI160/BMI280/MAX30105) | Done | ⚠️ graceful `-ENODEV` only — BMI280 wiring not yet ACKing (loose wiring suspected) |
| Phase 2 pipeline (Pool/Bus/Poll/Filter/Avg) | Done | ✅ `poll inject` → raw+filtered logs, stats counters |
| Phase 3 storage — plain NVS + littlefs | Done (step 1) | ✅ NVS put/get persists across reboot; littlefs write/read/ls + Zephyr `fs` shell verified |
| Phase 3 rest (settings, custom DB on `nv`) | Designed, not implemented | ❌ not yet |
| Phase 4–6 (BLE/Wi-Fi/hardening) | Stubs only | ❌ not yet |
