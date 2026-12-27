# 02 — Interfaces (the contracts)

Folder: `modules/interfaces/include/interfaces/` — header-only, no logic
beyond inline refcount helpers. Every other module compiles against these;
this is what lets drivers/features be swapped or unit-tested with fakes.

## `Sample.h` — normalized sensor reading (legacy/simple path)

```cpp
struct Sample {
    uint8_t id = 0;      // 1=BMI160, 2=BMI280, 3=MAX30105
    uint8_t n = 0;       // valid float count in v[]
    int64_t ts = 0;      // ms timestamp
    float v[8] = {};     // IMU: acc xyz, gyro xyz, temp · MAX30105: IR/red/green raw
};
```

Plain-old-data on purpose: the Phase 1 drivers fill it, `Poll` copies it
into pooled `Frame` payloads for Phase 2. Floats (not fixed point) because
all downstream DSP steps are float-based; raw counts ≤2²⁴ are exact in
float, so PPG precision is preserved.

## `Frame.h` — zero-copy payload handle (Phase 2 path)

```cpp
struct Block {                       // one pool slab
    std::atomic<int> refs{0};
    void *owner = nullptr;           // back-pointer to Pool
    void (*rel)(Block *) = nullptr;  // release callback into Pool
    Block *next = nullptr;           // free-list link (when free)
    uint8_t data[0];                 // payload follows header
};

struct Frame {                       // the handle that travels through queues
    uint8_t id = 0;
    uint32_t seq = 0;                // per-sensor sequence (loss detection)
    int64_t ts = 0;
    uint16_t len = 0;                // payload bytes (floats = len/4)
    Block *blk = nullptr;
    bool ok() const;                 // blk != nullptr
    void inc() const;                // refs++
    void dec() const;                // refs--; at 0 -> rel(blk) returns slab
    uint8_t *u8() const;             // payload bytes
    float *f32() const;              // payload as floats
};
```

**Ownership rule (the one thing to get right):** `Frame` is a POD handle
because Zephyr `k_msgq` copies bytes with `memcpy` — C++ copy constructors
are bypassed in queues. So refcounting is manual, mirroring Zephyr's own
`net_buf` idiom:

- Producer: `alloc()` (refs=1, mine) → fill → `bus.pub(f)` (bus incs per queue) → `dec()`
- Queue put: `inc()` before `k_msgq_put` (queue owns that ref)
- Queue get: ownership transfers with the copy (no inc)
- Consumer: `dec()` after use
- Fan-out: one `inc()` per subscriber delivery

## Lifecycle and capability interfaces

| Header | Interface | Why it exists |
|---|---|---|
| `ISvc.h` | `init()` / `start()` / `stop()` | Uniform lifecycle for Bus/Poll/FilterSvc/links — `App` starts everything the same way |
| `ISensor.h` | `read(Sample&)` / `name()` | One method drivers must implement; `Poll` adapts it to frames |
| `IStore.h` | `put/get/del(key, …)` | Storage contract (future custom DB on `nv` will implement; current `Nvs` uses numeric IDs) |
| `IFs.h` | `read(path,…)` / `write(path,…)` | File contract (Phase 3 `Fs` over littlefs) |
| `ILink.h` | `up()` / `send(bytes)` | Common shape for BLE/Wi-Fi transports (Phase 4/5) |
| `IStep.h` | `run(Frame&, Pool&) -> bool` | DSP pipeline step; `false` = no output yet (windowed steps buffer internally) |

## Why interfaces are separate from implementations

- Drivers/features bind to interfaces by reference; `App` is the only file
  that names concrete classes.
- Host tests (`native_sim`, Phase 6) substitute fakes implementing the same
  headers — zero changes to service code.
- `IStep::run` takes the frame by reference and mutates the payload
  in place: most steps (averaging, filtering) are in-place transforms, and
  the caller keeps ownership discipline simple (see Frame rule above).
