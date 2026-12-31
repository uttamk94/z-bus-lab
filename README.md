# z-bus-lab
Modular Zephyr RTOS firmware architecture for ESP32-S3 demonstrating concurrent I2C, SPI, and UART communication, Devicetree hardware abstraction, and RTOS synchronization primitives.

> **Code manual:** see [`doc/`](doc/README.md) — a file-by-file guide
> starting from `src/main.cpp`, explaining what each file does and why.

z-bus-lab is a modular embedded firmware project built on Zephyr RTOS targeting the ESP32-S3. It demonstrates practical, production-style implementations of on-board serial communication protocols (I2C, SPI, and UART) using Zephyr's Device Driver Model, custom Devicetree overlays, and multi-threaded synchronization.

```sh
build command 
~/zephyrproject$ source ~/zephyr-env/bin/activate
(zephyr-env) ~/zephyrproject$ west build -p always -b esp32s3_devkitc/esp32s3/procpu z-bus-lab
(zephyr-env) ~/zephyrproject$ west flash
(zephyr-env) ~/zephyrproject$ west espressif monitor
```

Use the board's **UART** USB-C port (CH340 bridge, `/dev/ttyUSB0`) for
flash + monitor: console/shell are on UART0, and the bridge chip works
regardless of application state (see flash partition section for why the
native USB port was abandoned). In the monitor: **Ctrl+]** exits
`idf_monitor`; Ctrl+C does not stop background shell modes (e.g.
`zb sensor hc04 watch` — stop it by typing `zb sensor hc04 stop`) and
may terminate the monitor itself.

memory mapping report generation

Run from the workspace root after a normal build. This prints a per-symbol,
per-file memory tree (bytes, %, address) and writes `build/ram.json` and
`build/rom.json`.

```sh
west build -t footprint      # RAM + ROM reports together
west build -t ram_report     # RAM only
west build -t rom_report     # ROM/flash only
```

Save the report to a file:

```sh
west build -t footprint > memory_report.txt
```

Note: the linker memory map (`build/zephyr/zephyr.map`, sections/symbols at
addresses) is generated automatically on every build, no command needed.

flash partition layout (16 MiB)

Implemented in `boards/esp32s3_devkitc_esp32s3_procpu.overlay` (custom
partitions replacing the stock 4 MiB table, flash raised to 16 MiB). No
factory partition — MCUboot A/B rollback is sufficient; its space is in `log`.

| Partition | Offset | Size | Purpose |
|---|---|---|---|
| `mcuboot` | `0x000000` | 128 KiB | Immutable bootloader |
| `image-0` slot0 | `0x020000` | 3 MiB | Running firmware |
| `image-1` slot1 | `0x320000` | 3 MiB | OTA target |
| `image-scratch` | `0x620000` | 64 KiB | MCUboot swap area |
| `littlefs` | `0x630000` | 448 KiB | Files: certificates, bundles |
| `btset` | `0x6A0000` | 64 KiB | BLE bonding keys (Zephyr settings NVS backend) |
| `nvs` | `0x6B0000` | 256 KiB | Raw kvss NVS owned by `storage/Nvs` (IDs in `interfaces/Ids.h`) |
| `nv` (database) | `0x6F0000` | 5.5 MiB | Future custom DB (bulk sensor/feature records) |
| `coredump` | `0xC70000` | 512 KiB | Crash dumps |
| `log` | `0xCF0000` | 3 MiB | Persistent log ring / blackbox |
| spare | `0xFF0000` | 64 KiB | Unallocated, flash end |

project structure and orchestration

```text
z-bus-lab/
├── CMakeLists.txt / Kconfig / prj.conf
├── boards/                 # UART0 console + flash partitions + sensor DT overlay
├── src/                    # main.cpp (entry), App.h/App.cpp (orchestrator)
└── modules/
    ├── platform/           # Thread, Mutex, MsgQ, Timer, I2c, Pool wrappers over Zephyr
    ├── interfaces/         # ISensor, ISvc, IStore, IFs, ILink, IStep, Sample, Frame (contracts)
    ├── drivers/            # Bmi160 (Zephyr driver wrap), Bmi280 + Max30105 (raw I2C), shell `read` each
    ├── services/           # bus (fan-out), poll (producer/injector), filter (DSP chain host)
    ├── dsp/                # Avg moving-average step (IStep pipeline)
    ├── storage/            # Nvs (raw kvss, own nvs partition) + Cfg (bound to NVS ids) + Fs (littlefs); nv reserved for custom DB
    ├── ble/                # BleLink/BleAdv/BleConn + DataSvc/LogSvc: advertising, pairing/bonding, data + log GATT services (Phase 4)
    ├── wifi/               # WifiLink (STA + NVS creds) + Rest (HTTP/HTTPS GET) (Phase 5, doc/12)
    ├── log/                # Log API (below) + LogStore persistent FCB ring (doc/10) + Dump stub
    └── shell/              # ALL shell/test commands (handler classes) under single root `zb` — excluded from prod builds
```

Diagrams (high-level architecture, dependency graph, data flow, threading,
memory maps): see [`doc/09-architecture-diagrams.md`](doc/09-architecture-diagrams.md).

Rules: headers are `.h` with one-line Doxygen `@brief` only (no doc
comments in `.cpp`); identifiers <32 chars, preferably <16. Each module has
its own `CMakeLists.txt` + `Kconfig` symbol (`CONFIG_APP_*`), sources added
to the `app` target only when enabled; modules depend only on
`interfaces` + `platform` public headers, never on each other's `.cpp`.

Orchestration: `App` (composition root in `src/App.cpp`) owns all modules,
wires them by interface reference, and starts them in dependency order
(storage → sensors → services → links). Data flows over typed `MsgQ`
queues between per-module threads — no direct service-to-service calls.
Phase 0 is implemented and verified on hardware: boot logs, platform
self-test (Thread+Mutex+MsgQ), and shell prompt all work.

sensors (phase 1, implemented — live verification pending wiring)

All on I2C0 (GPIO1=SDA, GPIO2=SCL; `i2c scan i2c@60013000` to probe):

| Sensor | Driver | Address | Shell |
|---|---|---|---|
| BMI160 IMU | wraps Zephyr `CONFIG_BMI160` sensor API | 0x68 | `bmi160 read` |
| BMI280 IMU | raw I2C (no upstream driver): chip-ID probe, soft reset, accel/gyro config, burst poll | 0x68 (module has no SDO pin; CS tied to 3V3) | `bmi280 read` |
| MAX30105 pulse | raw I2C FIFO: reset/probe, FIFO+SPO2 config, multi-LED slots IR/red/green, 18-bit raw counts (HR/SpO2 is Phase 2+) | 0x57 | `max30105 read` |
| HC-SR04 ultrasonic | Zephyr `hc-sr04` driver wrap (GPIO4 Trig / GPIO5 Echo via divider, 5 V module) | — | `hc04 read`; `hc04 watch` repeats every 5 s, `hc04 stop` ends it |

`Sample.v[8]`: IMU = accel xyz, gyro xyz, temp; MAX30105 = IR/red/green raw.
MAX30105 driver compiles/flashes cleanly; sensor not yet wired at build
test time (`no chip` at boot, `zb sensor max30105 read` → `-19`), hardware
verification pending wiring. BMI280 currently does not ACK (loose wiring
suspected — VCC measured ~0.45 V); drivers fail gracefully (`-ENODEV`)
until wiring is fixed.
Debug aids enabled: `CONFIG_I2C_SHELL`, `CONFIG_GPIO_SHELL`.

data pipeline (phase 2, implemented and hardware-verified)

Zero-copy design: producers burst into pooled blocks (`platform/Pool`,
64×4 KiB in PSRAM — octal 8 MiB enabled via `CONFIG_ESP_SPIRAM` +
`&psram0` DT size) and publish refcounted `Frame` handles (id/seq/ts/len,
~24 B) that fan out through `services/bus` to per-feature queues with
per-subscriber drop counters (lossless/crit stall enforcement lands with
Phase 3 storage). `services/poll` producers (fake injector now, real
sensor pollers after wiring fix) stamp seq/ts and publish. Features are
DSP chains (`interfaces/IStep`: `run(Frame&, Pool&) -> bool`, in-place
transform) hosted by `services/filter/FilterSvc`; first step is
`dsp/Avg` moving average (`CONFIG_APP_FILTER_WIN`). Verified on hardware:
`poll inject` → raw + filtered (`filt`) logs from the `cons` thread with
correct averages, `filter stats` in=8 out=8 drop=0, `bus stats` subs=2.

ble link (phase 4 in progress)

Peripheral role (Zephyr BT host): `BleLink` lifecycle (bt_enable →
settings load → callbacks), `BleAdv` advertising ("z-bus-lab",
DIS/BAS UUIDs, auto-restart on disconnect), `BleConn` connection +
**Just Works pairing (no PIN)** with bonding keys persisted by the
Zephyr settings backend on the dedicated 64 KiB `btset` partition
(carved from littlefs). Standard services DIS + BAS active (BAS level
placeholder 100 — no battery hardware; HRS deferred until MAX30105 HR
DSP exists). Custom services implemented: data service (Bus frames →
binary notify) and log service (live log stream via LogBack fan-out +
stored-log file transfer by seq cursor, CTRL characteristic for
commands/status). Shell: `zb ble stats` (adv/conn + data/live/file
counters). Verified on
hardware: `ble ok`, advertising on, `adv=1 conn=0`; pairing/bonding/
reconnect verified from a Linux BLE central (a phone pairing failure
was traced to a BT RX stack overflow and fixed — see `doc/11-ble.md`);
phone-side nRF Connect connected + bonded successfully (user-verified);
custom services E2E-verified from a Linux central (8 data frames,
16 live logs, 5 file lines, drop=0) and from nRF Connect on phone
(user-verified). See `doc/11-ble.md`.

Wi-Fi station (Phase 5): `WifiLink` — credentials from shell/BLE stored
in own raw NVS (ids 3/4, central registry), auto-connect at boot,
reconnect thread, async fetch jobs; `Rest` — minimal HTTP/HTTPS GET
directly over zsock (HTTP/1.0 wire, TLS 1.2 with 6 embedded root CAs,
chunked dechunking, body capped at the 511 B response buffer; no
libcurl — native Zephyr stack + mbedTLS keeps the image lean). Shell:
`zb wifi <connect|status|fetch|disconnect|forget>`; the BLE Wi-Fi
service (CTRL ops connect/fetch/disconnect/forget + STATUS read)
drives the same `IWifi` interface from a phone. Verified on
hardware: connect to AP + DHCP IP, plain-HTTP fetch from a LAN host
server (`http=200`, body verbatim), HTTPS fetch of example.org
(`http=200`), and BLE op=0/op=1 control from a Linux central.
See `doc/12-wifi.md` for the TLS/STA lessons (no connect-result event
with AUTO_DHCPV4, SNI/groups in ClientHello, record-size and
per-tag credential limits) and the library-choice rationale (custom
GET over native zsock/mbedTLS instead of libcurl; `http_client` only
if richer HTTP is needed).

universal logging API

One static class in `modules/log/` (`log/Log.h`) used everywhere instead of
raw `LOG_*` macros. All calls are printf-style, tagged, and filtered at
runtime by a minimum level (default: info):

```cpp
Log::v("temp", "raw %d", raw);   // verbose
Log::d("temp", "value %.2f", v); // debug
Log::i("app", "init");           // info
Log::w("wifi", "retry %d", n);   // warn
Log::e("ble", "send fail %d", rc); // error
Log::c("store", "nv full");      // critical
Log::f("app", "fatal %d", rc);   // fatal (flushes log)
Log::set(Lv::D);                 // runtime filter, also: shell `app log v`
```

Zephyr has four severities, so mapping is: `v`/`d` → `LOG_DBG`,
`i` → `LOG_INF`, `w` → `LOG_WRN`, `e`/`c`/`f` → `LOG_ERR` (the runtime
filter still distinguishes them). Internally one core `send()` formats
with `vsnprintk` into a 192-byte stack buffer and emits via the matching
`LOG_*` macro; the Zephyr module name is `zlog` (`log` collides with
Zephyr's own). Trade-off: formatting cost + buffer truncation vs.
zero-copy packaged logging. Each line also carries timestamp and creating
thread name/id (`CONFIG_LOG_THREAD_ID_PREFIX=y`; give every worker thread a
distinct name via `Thread::start(..., name)`), e.g.
`<inf> [  0 main] zlog: [app] init` vs `<inf> [  5 test] zlog: [app] worker run`.

C++17 support analysis

Tested on ESP32-S3 with this project's configuration (C++17, exceptions and
RTTI enabled, newlib, full libstdc++): a runtime test harness exercising the
features below printed `RESULT 9/9 passed` on hardware.

Supported (verified running on hardware):

- Language: structured bindings, inline variables, `if`/`switch`
  init-statements, `constexpr if`, fold expressions, class template argument
  deduction, nested namespaces, `[[nodiscard]]`/`[[maybe_unused]]`/
  `[[fallthrough]]`
- New STL types: `std::optional`, `std::variant`, `std::any`,
  `std::string_view`, `std::byte`, `make_unique`/`shared_ptr`/`weak_ptr`
- Containers/algorithms: `vector`, `map`, `unordered_map`, `set`, `array`,
  `string`, `sort`
- I/O in RAM/console: `iostream`, `sstream`, `iomanip`
- `std::regex`, `std::atomic`/`atomic_flag`, `std::chrono` + classic
  locale/`put_time`
- Exceptions (`throw`/`try`/`catch`) and RTTI (`dynamic_cast`/`typeid`)
- `std::filesystem::path` manipulation (`parent_path`, `filename`,
  `extension`, `operator/`)

Not supported in current configuration:

- Threading STL (`std::thread`, `mutex`, `shared_mutex`,
  `condition_variable`, `future`/`async`): compile error — the SDK libstdc++
  is built single-threaded (no gthreads). Use Zephyr `k_thread`/`k_mutex`
  instead.
- Real filesystem access (`std::filesystem::exists`/`status`, `<fstream>`):
  `exists` fails to link (`_stat_r` undefined; no `CONFIG_FILE_SYSTEM`/mounted
  FS), and `ifstream` crashes in `__sfp`/`_fopen_r`. Path string operations
  above are the only usable part.
- Named locales beyond the C/classic locale: newlib locale support is
  minimal (only classic tested).

Caveats: features are supported but not free — a test harness using regex +
locale + filesystem-path code grew the image by ~150 kB (707 kB vs 554 kB).
C++20 features (concepts, coroutines, ranges) remain off since the project
compiles as C++17.

