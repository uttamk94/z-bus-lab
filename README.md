# z-bus-lab
Modular Zephyr RTOS firmware architecture for ESP32-S3 demonstrating concurrent I2C, SPI, and UART communication, Devicetree hardware abstraction, and RTOS synchronization primitives.

z-bus-lab is a modular embedded firmware project built on Zephyr RTOS targeting the ESP32-S3. It demonstrates practical, production-style implementations of on-board serial communication protocols (I2C, SPI, and UART) using Zephyr's Device Driver Model, custom Devicetree overlays, and multi-threaded synchronization.

```sh
build command 
~/zephyrproject$ source ~/zephyr-env/bin/activate
(zephyr-env) ~/zephyrproject$ west build -p always -b esp32s3_devkitc/esp32s3/procpu z-bus-lab
(zephyr-env) ~/zephyrproject$ west flash
(zephyr-env) ~/zephyrproject$ west espressif monitor
```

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
| `storage` (nvs/settings) | `0x630000` | 256 KiB | Config, Wi-Fi creds, certs, BLE bonding |
| `littlefs` | `0x670000` | 512 KiB | Files: certificates, bundles |
| `nv` (database) | `0x6F0000` | 5.5 MiB | Bulk sensor/feature records |
| `coredump` | `0xC70000` | 512 KiB | Crash dumps |
| `log` | `0xCF0000` | 3 MiB | Persistent log ring / blackbox |
| spare | `0xFF0000` | 64 KiB | Unallocated, flash end |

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

