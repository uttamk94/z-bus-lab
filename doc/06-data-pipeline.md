# 06 — Data pipeline (Phase 2): Bus, Poll, DSP chain

Files: `modules/services/bus/`, `modules/services/poll/`,
`modules/services/filter/`, `modules/dsp/`, plus `Frame`/`Pool` groundwork
(chapters 02/03). This is the runtime heart of the system: producers →
distributor → per-feature processing → consumers, with zero payload copies.

```text
injector / sensor pollers ──► Bus.inQ ──► Bus thread fans out handle copies
                                          ├─► filtIn ──► FilterSvc [Avg] ──► filtOut ─┐
                                          └─► rawQ ──────────────────────────────────┤
                                                                                       ▼
                                                                                 cons thread
```

## `Bus` — fan-out distributor (`services/bus/Bus.cpp`)

- `pub(const Frame&)` — copies the handle into its input queue
  (refcount `inc()` first; drop + `dropIn` counter if full, never blocks).
- Distributor thread (`bus`, 2 KiB stack): pops a frame, updates the
  last-value cache (per sensor id, mutex-guarded), then `put`s a copy
  (another `inc()`) into each subscriber queue — a full subscriber queue
  drops *for that subscriber only* (`subDrop[i]++`), others proceed.
  This isolation is the point: one slow feature cannot stall the rest.
- `sub(q, crit)` registers up to 4 queues. `crit` marks a lossless
  subscriber (storage, Phase 3): the flag is stored now; stall
  enforcement (distributor waits instead of dropping) arrives with the
  storage subscriber that needs it.
- `stat(Stat&)` exposes in/drop/per-sub drops; shell: `bus stats`.
- `last(id, out)` returns the cached frame for an id (shell/BLE "current
  value" reads without consuming queues).

## `Poll` — producers (`services/poll/Poll.cpp`)

Owns a thread (`poll`) whose loop currently just sleeps — real per-bus
polling schedules land with sensor wiring. What exists today is the
**fake injector**, which is also the Phase 2 test driver: shell
`poll inject` allocates 8 pooled frames (id=1, floats `v[ch] = i + ch*10`,
`v[2]` overwritten with 9.81 as a gravity-flavored constant), stamps
seq/ts, `bus_.pub(f)`, releases its ref. When hardware is ready, real
producers replace this loop body: `ISensor::read(Sample&)` → copy floats
into a pool block → `pub`. Nothing downstream changes.

## DSP steps (`modules/dsp/Avg.cpp`, `interfaces/IStep.h`)

```cpp
// IStep: transform in place, false = no output yet
virtual bool run(Frame &f, Pool &pool) = 0;
```

`Avg` (window from `CONFIG_APP_FILTER_WIN`, default 4, clamped 1..16)
keeps per-channel ring buffers over the first 8 float channels, writes
the running averages back into the same payload, always returns true.
Windowed steps (FFT, peak detection) buffer internally and return false
until they have enough samples — the chain host just drops those frames
(no counter penalty: buffering isn't loss). Future steps (biquad, FFT via
CMSIS-DSP) implement the same one-method interface.

## `FilterSvc` — chain host (`services/filter/FilterSvc.cpp`)

Thread (`filter`) loop, per frame:

1. `in_` timed-get (100 ms) → `inN_++`, save `lastIn_`
2. Run each step in `steps_` in order; any `false` → release frame, done
3. `inc()` + `out_.put()` (queue owns the new ref; on failure `dropN_++`)
4. Save `lastOut_`, `outN_++`, release local ref

Ownership is the chapter-02 discipline applied mechanically — every
`put` is preceded by `inc()`, every owned ref gets exactly one `dec()`.
Shell: `filter stats` prints counters + last output.

## `App` consumer (`consLoop`, chapter 01)

Subscribed directly to the bus (`rawQ_`) *and* receives `filtOut_`:
each iteration drains one raw frame (logged) else one filtered frame
(logged). This is the Phase 2 demonstration that **two features read the
same stream in parallel** — raw tap and filtered tap — and it is the
plug-in point where storage/BLE/Wi-Fi consumers attach in later phases
(each as another `sub()` registration + consumer loop, no Bus changes).

## Verified behavior (hardware, UART shell)

```text
<inf> [  0 main] zlog: [app] pool ok left=64
<inf> [  6 cons] zlog: [cons] raw  id=1 seq=7 v0=7.0 v2=9.81
<inf> [  6 cons] zlog: [cons] filt id=1 seq=7 v0=5.5 v6=65.5   (avg of 4,5,6,7)
shell> filter stats   → in=8 out=8 drop=0, last v0=5.50 v6=65.50 seq=7
shell> bus stats      → in=8 drop=0 subs=2
```

Pool memory comes from PSRAM (`shared_multi_heap_alloc`, OCTAL 8 MiB —
chapter 08) with a DRAM `new[]` fallback, so the design scales from
64 blocks today to hundreds in PSRAM without API changes.
