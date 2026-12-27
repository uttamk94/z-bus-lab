# 09 — Architecture diagrams

## 1. High-level architecture

```mermaid
flowchart LR
    subgraph HW["Hardware: ESP32-S3 DevKitC"]
        S1["BMI160 IMU<br/>I2C 0x68"]
        S2["BMI280 IMU<br/>I2C 0x68, no SDO pin"]
        S3["MAX30105 PPG<br/>I2C 0x57"]
        PSRAM["8 MiB octal PSRAM<br/>frame pool"]
        FLASH["16 MiB QSPI flash<br/>partitions, chapter 08"]
    end

    subgraph APP["Application (this project)"]
        DRV["drivers<br/>Bmi160, Bmi280, Max30105"]
        POLL["services/poll<br/>producers + fake injector"]
        BUS["services/bus<br/>fan-out distributor"]
        DSP["dsp/Avg<br/>future: Biquad, FFT"]
        FILT["services/filter<br/>chain host thread"]
        CONS["App consumer<br/>raw + filtered log"]
        STUB["ble, wifi<br/>stubs, Phases 4-5"]
    end

    subgraph PLAT["Platform (wrappers)"]
        POOL["Pool + Frame handles<br/>zero-copy payloads"]
        SYNC["Thread, Mutex, MsgQ, Timer"]
        I2C["I2c<br/>bus lock + transactions"]
    end

    S1 --> DRV
    S2 --> DRV
    S3 --> DRV
    DRV --> POLL
    POLL -->|"Frame handles"| BUS
    BUS -->|"filtIn queue"| FILT
    BUS -->|"rawQ queue"| CONS
    FILT --> DSP
    FILT -->|"filtOut queue"| CONS
    CONS -.-> STUB
    PSRAM -.-> POOL
    POOL -.-> POLL
    POOL -.-> BUS
    SYNC -.-> DRV
    I2C -.-> DRV
```

Dashed arrows are supporting services, not data flow. Future consumers
(storage/BLE/Wi-Fi) attach as additional `Bus` subscribers — producers
and existing features do not change (chapter 06).

## 2. Component / dependency graph

Arrows point from a module to what it **depends on** (compile-time
includes). `App` is the only module that depends on concrete classes;
everything else depends only on `interfaces` + `platform`.

```mermaid
flowchart TD
    APP["src/App<br/>composition root"]
    DRV["drivers<br/>Bmi160 Bmi280 Max30105"]
    BUS["services/bus"]
    POLL["services/poll"]
    FILT["services/filter"]
    DSP["dsp (Avg)"]
    STUB["ble, wifi, log/Dump<br/>stubs"]
    LOG["log/Log<br/>universal API"]
    PLAT["platform<br/>Thread Mutex MsgQ Timer I2c Pool"]
    IFACE["interfaces<br/>ISensor ISvc IStore IFs ILink IStep Sample Frame"]
    ZEP["Zephyr kernel, drivers, logging, shell"]

    APP --> DRV
    APP --> BUS
    APP --> POLL
    APP --> FILT
    APP --> PLAT
    APP --> LOG
    DRV --> IFACE
    DRV --> PLAT
    DRV --> LOG
    POLL --> BUS
    POLL --> PLAT
    POLL --> IFACE
    FILT --> DSP
    FILT --> PLAT
    FILT --> IFACE
    FILT --> LOG
    BUS --> PLAT
    BUS --> IFACE
    BUS --> LOG
    DSP --> IFACE
    STUB --> IFACE
    PLAT --> IFACE
    PLAT --> ZEP
    LOG --> ZEP
    APP --> ZEP
```

Notes: `Pool` (platform) implements the allocator for `Frame` blocks
defined in `interfaces`; `Poll` is the only service that depends on
another service (`Bus`), and only on its public header. `log/Log`
depends on nothing in the app, which is why every module can log through
it without cycles.

## 3. Data flow (one injected frame, end to end)

```mermaid
sequenceDiagram
    participant SH as Shell
    participant PL as Poll
    participant POOL as Pool PSRAM
    participant BUS as Bus thread
    participant FILT as Filter thread
    participant CONS as Cons thread

    SH->>PL: poll inject
    loop i = 0..7
        PL->>POOL: alloc, refs = 1
        PL->>PL: fill id, seq, ts, floats v0..v6
        PL->>BUS: pub frame, inc refs = 2
        PL->>POOL: dec, refs = 1 (bus queue owns)
        BUS->>BUS: pop input frame
        BUS->>CONS: put rawQ copy, inc
        BUS->>FILT: put filtIn copy, inc
        BUS->>POOL: dec input ref
        FILT->>FILT: Avg run in place, window 4
        FILT->>CONS: put filtOut copy, inc, dec local
        CONS->>CONS: get raw, log raw, dec
        CONS->>CONS: get filt, log filt, dec
    end
    Note over BUS,POOL: block returns to pool when last ref drops
```

Verified output of exactly this flow (chapter 06): raw seq 0..7 logged,
filtered seq 7 shows `v0=5.5` (average of 4,5,6,7), counters
`in=8 out=8 drop=0`.

## 4. Startup orchestration

```mermaid
flowchart TD
    M["main: static App app"] --> I["App init"]
    I --> P["pool init<br/>PSRAM alloc, DRAM fallback"]
    P --> B["bus init + sub rawQ, filtIn"]
    B --> F["make FilterSvc + init steps"]
    F --> PL["make Poll + init"]
    PL --> S["construct sensors<br/>I2c per addr + driver probe<br/>ready or not-ready warn"]
    S --> ST["App start"]
    ST --> T1["bus start, thread bus"]
    T1 --> T2["filter start, thread filter"]
    T2 --> T3["poll start, thread poll"]
    T3 --> T4["cons start, thread cons"]
    T4 --> OK["log pipeline ok, print Hello<br/>main returns, static App persists"]
```

Sensor probes that fail (unwired) log a warning and startup continues —
a missing sensor must never block the rest of the system.

## 5. Threading model

| Thread | Owner | Priority | Work |
|---|---|---|---|
| `main` | Zephyr | default | `App::init/start`, then exits (threads persist) |
| `bus` | `Bus` | 6 | fan-out loop, 100 ms queue timeout |
| `filter` | `FilterSvc` | 6 | DSP chain loop, 100 ms timeout |
| `poll` | `Poll` | 6 | producer loop (idle sleep until real polling) |
| `cons` | `App` | 6 | raw + filtered consumer, logs derived data |
| `test` | `App` self-test | 5 | only when `CONFIG_APP_FILTER=n` |
| log process | Zephyr | — | deferred log flushing to UART backend |
| shell | Zephyr | — | UART shell over UART0 |

Every queue crossing is non-blocking for producers (`K_NO_WAIT` put);
consumers use timed gets so stop flags stay responsive. See the Frame
ownership rule (chapter 02) for refcount discipline at each hop.

## 6. Memory maps

Flash (16 MiB, chapter 08 table for offsets):

```text
0x000000 +---------------+ 128 KiB  mcuboot
         +---------------+ 3 MiB    slot0 (image-0)
         +---------------+ 3 MiB    slot1 (image-1, OTA)
         +---------------+ 64 KiB   scratch
         +---------------+ 512 KiB  littlefs
         +---------------+ 256 KiB  nvs
         +---------------+ 5.5 MiB  nv database
         +---------------+ 512 KiB  coredump
         +---------------+ 3 MiB    log ring
0xFF0000 +---------------+ 64 KiB   spare
0x1000000+----------------+
```

RAM (current build, linker report):

```text
Internal SRAM 512 KiB total (399 KiB usable DRAM region by linker)
  +-- static data/BSS + stacks   ~97 KiB (99,360 B, recheck build)
  +-- newlib heap arena          ~300 KiB (remaining DRAM)
PSRAM 8 MiB (octal, enabled)
  +-- frame pool                  64 blocks x 4 KiB = 256 KiB
       (shared-multi-heap allocation; rest reserved)
RTC SRAM 16 KiB                  unused
```

## 7. Implementation structure (files by area)

```text
z-bus-lab/
|-- CMakeLists.txt            app target + add_subdirectory(modules/*)
|-- Kconfig                   sources every module Kconfig (chapter 08)
|-- prj.conf                  grouped feature config
|-- boards/*.overlay          console, partitions, PSRAM, sensor DT nodes
|-- dts/bindings/zb,*.yaml    custom bindings (bmi280, max30105)
|-- src/
|   |-- main.cpp              entry (static App)
|   |-- App.h/App.cpp         orchestrator (chapter 01)
|-- modules/
|   |-- interfaces/           contracts (chapter 02)
|   |-- platform/             Thread Mutex MsgQ Timer I2c Pool (chapter 03)
|   |-- log/                  Log API + Dump stub (chapters 04, 07)
|   |-- drivers/              Bmi160 Bmi280 Max30105 (chapter 05)
|   |-- dsp/                  Avg step (chapter 06)
|   |-- services/bus/         fan-out distributor (chapter 06)
|   |-- services/poll/        producer/injector (chapter 06)
|   |-- services/filter/      chain host (chapter 06)
|   |-- storage/ (Nvs/Cfg/Fs), ble/ wifi/ stubs (chapter 07)
|   `-- shell/                app shell commands (chapter 07)
`-- doc/                      this manual
```

Each module directory follows the same internal pattern:
`include/<area>/*.h` public headers, `src/*.cpp` implementations,
own `CMakeLists.txt` (sources -> `app` target when its `CONFIG_APP_*`
is on) and own `Kconfig`.
