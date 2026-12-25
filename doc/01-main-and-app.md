# 01 — Entry point and orchestration

Files: `src/main.cpp`, `src/App.h`, `src/App.cpp`

## `main.cpp` — deliberately boring

```cpp
int main(void)
{
	static zb::App app{};          // <-- static is load-bearing, see below

	int rc = app.init();
	if (rc != 0) {
		return rc;
	}
	return app.start();
}
```

All it does is construct the orchestrator and run its two lifecycle calls.
No logic, no hardware access — everything else lives in modules.

**Why `static`?** `App` owns objects that outlive `main()` (threads,
queues, pool). The first version used a stack local:

```cpp
zb::App app{};   // BUG (fixed): destructors run when main() returns
```

When `main()` returned, C++ destroyed `App` and its members — freeing
thread stacks and queue buffers **while the bus/filter/poll/consumer
threads were still running**. The board crash-looped (watchdog resets,
USB re-enumerating, host writes timing out). Making `app` static means its
destructor never runs in production (Zephyr does not run static destructors
on main-thread exit), so the threads' owner outlives them forever. This is
the standard Zephyr C++ pattern for long-lived objects.

## `App.h` — ownership declarations

`App` members are the complete object graph. Only four kinds:

- `Mutex i2cM_` — the single lock shared by all I2C devices on I2C0
- Pipeline (under `#ifdef CONFIG_APP_FILTER`): `Pool pool_`, `Bus bus_`,
  three `MsgQ<Frame>` queues, `unique_ptr<FilterSvc>`, `unique_ptr<Poll>`,
  consumer `Thread cons_`, `runCons_` atomic stop flag, raw pool memory ptr
- Sensors (each under its own `#ifdef CONFIG_APP_*`): one `I2c` bus object
  (device + address + shared mutex) and one driver object per sensor

Conditional members exist so features compile in/out purely via Kconfig
(`CONFIG_APP_FILTER` etc. in `prj.conf`) with zero changes here.

## `App.cpp` — wiring in dependency order

`init()` (construct + configure, no threads yet):

1. Pipeline: allocate pool memory (PSRAM via
   `shared_multi_heap_alloc(SMH_REG_ATTR_EXTERNAL, …)` when
   `CONFIG_ESP_SPIRAM`, DRAM `new[]` fallback), `pool_.init(mem, 4096, 64)`
2. `bus_.init()`, subscribe `rawQ_` and `filtIn_` to the bus
3. Construct `FilterSvc(filtIn_, filtOut_, pool_)`, construct `Poll(bus_, pool_)`
4. Sensors: build each `I2c` (bus device from devicetree + address +
   shared `i2cM_`), construct the driver (which probes its chip), log
   `ok` / `not ready` per sensor. A missing sensor is a warning, never fatal.

`start()` (spawn threads):

1. `bus_.start()` → distributor thread (`bus`)
2. `filter_->start()` → chain thread (`filter`)
3. `poll_->start()` → producer thread (`poll`)
4. Consumer: `cons_.start(consLoop, this, …, "cons")`
5. Log `pipeline ok`, print the original `Hello, C++ world!` (kept as a
   smoke-test marker), return 0

`main()` then returns — in Zephyr the kernel keeps running all other
threads (shell, log process, pipeline) indefinitely.

## `consLoop` — the Phase 2 output end

```cpp
while (self->runCons_.load()) {
    Frame f;
    if (self->rawQ_.get(f, 100)) {          // raw subscriber copy
        Log::i("cons", "raw id=%d seq=%u v0=%.1f v2=%.2f", …);
        f.dec();                            // release our ref
        continue;
    }
    if (self->filtOut_.get(f, 0)) {         // filtered copy
        Log::i("cons", "filt id=%d seq=%u …", …);
        f.dec();
    }
}
```

It demonstrates fan-out: the same injected frame is consumed twice —
once raw (direct bus subscriber) and once filtered (via FilterSvc) —
on two different threads. In Phases 3–5 this consumer is where storage,
BLE, and REST forwarding will attach (as further bus subscribers).

## Fallback path (`#else` when `CONFIG_APP_FILTER` is off)

Still contains the Phase 0 self-test: a one-shot `Thread` + `Mutex` +
`MsgQ<Sample>` ping-pong executed synchronously in `start()`. Kept so the
platform wrappers stay exercised even in minimal builds; not used in the
current configuration.

## Verified behavior

Boot over UART shows `init` → `pool ok left=64` → per-sensor ready/not-ready
→ `pipeline ok` → `Hello, C++ world!`, and the board stays up indefinitely
(no reset loop — the symptom that exposed the original `App` lifetime bug).
