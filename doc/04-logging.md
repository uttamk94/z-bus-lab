# 04 — Universal logging API

Files: `modules/log/include/log/Log.h`, `modules/log/src/Log.cpp`
(plus `Dump.h/.cpp`, a Phase 6 stub kept intentionally — see chapter 07).
Every message sent through this API (and every kernel/driver log) is
also persisted to the FCB log ring by the backend in `LogBack.cpp` —
see chapter 10.

## The API (the only way app code logs)

```cpp
Log::v("temp", "raw %d", raw);      // verbose
Log::d("temp", "value %.2f", v);    // debug
Log::i("app", "init");              // info
Log::w("wifi", "retry %d", n);      // warn
Log::e("ble", "send fail %d", rc);  // error
Log::c("store", "nv full");         // critical
Log::f("app", "fatal %d", rc);      // fatal (flushes)
Log::set(Lv::D);                    // runtime minimum level
```

Every call is printf-style: first argument is a short tag (module name),
second is a format string, rest are arguments. Seven single-letter methods
match the severity ladder `Lv::{V,D,I,W,E,C,F}` (increasing severity).

## How it is implemented (one core, `Log::send`)

The public methods are one-line templates in the header that forward to a
single private variadic core:

```cpp
template <typename... A>
static void i(const char *tag, const char *fmt, A... a)
{
    send(Lv::I, tag, fmt, a...);
}
```

`send()` in `Log.cpp` then:

1. Drops the message if `lv < min_` (runtime filter, default `Lv::I`) —
   cheap gate *before* any formatting work.
2. Formats with `vsnprintk` into a 192-byte stack buffer (float support
   via `CONFIG_CBPRINTF_FP_SUPPORT=y`).
3. Emits through the matching Zephyr macro — the module is registered
   once in this file: `LOG_MODULE_REGISTER(zlog, LOG_LEVEL_DBG)`.
   (`zlog` because `log` collides with Zephyr's own logging module.)
4. For `Lv::F`, calls `log_flush()` so the message reaches the backend
   before the system potentially dies.

**Level mapping is forced by Zephyr:** it has four severities, so
`v`/`d`→`LOG_DBG`, `i`→`LOG_INF`, `w`→`LOG_WRN`, `e`/`c`/`f`→`LOG_ERR`.
All seven remain distinguishable through our runtime filter; compile-time
debug output survives because this TU registers at `LOG_LEVEL_DBG`
regardless of the default level.

Every line also carries the deferred backend's timestamp and — thanks to
`CONFIG_LOG_THREAD_ID_PREFIX=y` — the **creating thread's name/id**:

```text
<inf> [  0 main] zlog: [app] init
<inf> [  6 cons] zlog: [cons] raw id=1 seq=0 v0=0.0 v2=9.81
```

That prefix is what makes multi-thread failures debuggable: you can see
which thread produced each line. Thread names come from
`Thread::start(..., name)` (chapter 03) — always give workers distinct
short names.

## Runtime control

- `Log::set(Lv)` / `Log::get()` — C++ API (atomic-backed `min_`).
- Shell: `zb log v|d|i|w|e|c|f` sets the same filter and emits a verbose
  test line, so level changes are immediately visible (chapter 07).

## Trade-offs (accepted deliberately)

- Formatting into a stack buffer costs CPU/stack vs. Zephyr's zero-copy
  packaged logging, and long messages truncate at 192 bytes. In exchange:
  one uniform API, per-tag filtering, and no per-file `LOG_MODULE_*`
  boilerplate anywhere in app code.
- All messages attribute to the `zlog` Zephyr module; per-module Zephyr
  runtime filtering by sampler name is replaced by our tag text + `Lv`
  filter.
- Per-tag statistics/rate-limiting was analyzed and **rejected for now**
  (cost > benefit at current scale; the central `send()` choke point
  makes it a ~30-line addition later if a flooding tag ever appears).

## Rule: never execute logic inside a log call's arguments

Log calls must contain only plain values (locals, literals, simple field
reads). Any call with side effects — `init()`, `mount()`, apply/submit
operations — must run in its own statement *before* the log line:

```cpp
int rc = cfg_->init();                                  // correct
Log::i("app", "cfg %s", rc == 0 ? "ok" : "fail");       // log result only

// WRONG (was in App.cpp, found in review):
Log::i("app", "cfg %s", cfg_->init() == 0 ? "ok" : "fail");
```

Why: logging can be filtered or compiled out (runtime level, or a future
macro-based Log API); if arguments are elided, embedded side effects
silently never run and business logic breaks. Our current template API
always evaluates arguments, but no code may rely on that.
