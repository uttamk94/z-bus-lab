# 10 — Persistent log ring (FCB backend)

Files: `modules/log/src/LogBack.cpp` (Zephyr backend glue),
`modules/log/src/LogStore.cpp` + `include/log/LogStore.h` (FCB store +
writer thread), `modules/shell/src/LogShell.cpp` (readback commands).
Gated by `CONFIG_APP_LOGSTORE` (with `CONFIG_FCB` selected); production
builds without it contain no backend.

## How logs reach flash

```text
kernel / drivers / app Log::v/d/i/w/e/c/f
        |
        v
Zephyr log core (deferred queue) -- dispatch --> UART backend (console, unchanged)
        |
        +--> logback backend (this module)
               |  format line via log_output (LOG_OUTPUT_TEXT, no colours)
               |  enqueue pooled Frame (K_NO_WAIT from backend process?)
               v
             LogStore writer thread ("logwr")
               |  build Ent{seq, ts, lvl} + text, fcb_append (+rotate on full)
               v
             FCB ring on the 3 MiB `log` partition (768 x 4 KiB sectors)
```

- The backend is registered with `LOG_BACKEND_DEFINE(logback, api, true)`
  (autostart). Its `.init` raises its filter level to DBG for every
  source (`log_filter_set` loop), so capture includes verbose/debug
  independent of the console level. Source-module compile/runtime
  filtering still applies upstream (standard Zephyr semantics).
- `.process` formats one message into a 256-byte line buffer and hands
  it to `LogStore::push()` (pool Frame + queue; drop counted, never
  blocks the log process thread).
- **Panic path:** `.panic` flips a flag; subsequent `process` calls
  append synchronously (`LogStore::appendSync`) bypassing queue/thread.
- `.dropped` forwards Zephyr's dropped-message count into store stats.

## Entry format and ring behaviour

Each FCB entry payload is `Ent` (12 B: `seq u32, ts_ms u32, lvl u8,
pad[3]`) followed by the formatted text line (timestamp, level, thread,
module — same rendering as the UART console). FCB appends sequentially;
when a sector fills, appending continues in the next; when the ring is
full, the oldest sector is erased (`fcb_rotate`) and reused — pure FIFO,
whole 3 MiB usable as one ring, no files or filesystem involved.
`seq` is assigned by the writer thread and **recovered at init** from
the last stored entry (`fcb_offset_last_n(1)`), so sequence numbers stay
monotonic across reboots — this is what a future BLE "dump from seq N"
resume relies on.

Wear estimate: at ~10 lines/s × ~120 B, one sector fills in ~3 s and
the ring wraps in ~50 min, so each sector is erased roughly once/hour
(~10 years at 100k erase cycles). Sustained 100 lines/s shortens that
tenfold; the drop counters in `zb log stats` make abuse visible.

## Reading back

One iterator serves every transport (shell now, BLE in Phase 4):

- `LogStore::dump(n, cb, arg)` — last *n* entries (or all when n≤0),
  via `fcb_offset_last_n` + `fcb_getnext`, or `fcb_walk` for all.
- `LogStore::stat()` — entry count (walk), appends, drops, last seq,
  free sectors (`fcb_free_sector_cnt`).
- `LogStore::clear()` — `fcb_clear` (all sectors erased, seq resets).

Shell surface (`zb log …`, in `LogShell.cpp` via `Reg::logStore`):

```text
zb log stats          count/appends/drops/lastSeq/freeSectors
zb log dump [n]       print last n stored lines as "[seq] <text>"
zb log clear          erase the ring
```

(Plain `printk` output bypasses the log core and is not stored; all
project code logs through `Log::`, so nothing important is missed.
Zephyr's own `fs` shell commands are unrelated to this raw partition.)

## Verified on hardware

Boot logs `logstore ok`; `zb log stats` → `count=40 appends=20
drops=0 …` (two boots retained in ring); `zb poll inject` +
`zb log dump 5` returned the stored cons lines with correct seq;
after reboot seq continued monotonically (`lastSeq=56`, dump entry
`[72]` after inject) instead of restarting — persistence and resume
both proven. Build: pristine, 0 warnings.
