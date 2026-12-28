# 03 — Platform wrappers

Folder: `modules/platform/` — thin RAII wrappers over Zephyr kernel/driver
APIs. Everything above this layer (drivers, services, App) uses only these
classes, never raw `k_thread`/`k_mutex`/`k_msgq` calls. This is also the
answer to "no `std::thread`": the SDK libstdc++ is single-threaded, so
Zephyr threads are wrapped instead.

## `Thread` (`Thread.h/.cpp`)

```cpp
using Fn = void (*)(void *);
int start(Fn fn, void *arg, uint32_t stackSize, int prio, const char *name = "zb");
int join();
```

- `start()` frees any previous stack first (safe once the old thread is
  joined — enables stop/start cycles without leaking), then allocates the
  stack with `new (std::nothrow) k_thread_stack_t[]`
  (element count via `K_THREAD_STACK_LEN(bytes)`), then `k_thread_create`
  with a static trampoline (`entry`) that recovers `this` and calls
  `fn_(arg_)`. The thread name is set via `k_thread_name_set` — that's
  what makes log lines show `[ 6 filter]`, `[ 6 cons]` etc.
  (with `CONFIG_LOG_THREAD_ID_PREFIX`).
- Destructor frees the stack: **contract is join-first** (stated in the
  header brief). The original crash-loop bug was violating the lifetime
  equivalent at `App` scope — see chapter 01.
- Non-copyable (deleted copy ctor/assignment).

## `Mutex` + `Lock` (`Mutex.h/.cpp`)

`k_mutex_init/lock(K_FOREVER)/unlock` behind `lock()`/`unlock()`, plus the
RAII guard used everywhere:

```cpp
Lock lk(mutex);          // locks here, unlocks at scope exit
// critical section
```

`Lock` deletes copy operations (a copied guard would double-unlock).

## `MsgQ<T>` (`MsgQ.h`, header-only template)

```cpp
template <typename T> class MsgQ {
public:
    explicit MsgQ(uint32_t depth);   // buffer heap-allocated in ctor
    bool put(const T &item);         // K_NO_WAIT, false if full
    bool get(T &item);               // K_NO_WAIT
    bool get(T &item, uint32_t ms);  // timed wait (thread loops)
};
```

Runtime depth (not a template parameter) is deliberate: `Bus` stores
`MsgQ<Frame>*` subscribers of one common type. Templates can't be used
with `k_msgq` copy semantics problems for refcounted types — see the
Frame ownership rule in chapter 02 (manual inc/dec at queue boundaries).

## `Timer` (`Timer.h/.cpp`)

Wraps `k_timer` with a function-pointer callback, recovered via
`CONTAINER_OF` in the expiry trampoline. Periodic start/stop. Currently
unused by the pipeline (Poll will use it for real sensor scheduling);
compiled in as part of the platform surface.

## `I2c` (`I2c.h/.cpp`)

One object per (bus device, address), sharing one `Mutex` for the whole
bus (owned by `App`):

```cpp
int rd(uint8_t reg, uint8_t *buf, uint32_t len);   // locked burst read
int wr(uint8_t reg, const uint8_t *buf, uint32_t len);
Lock lock();                                        // for multi-transfer sequences
bool ok() const;                                    // device_is_ready
```

Every transaction takes the bus lock, so concurrent pollers/features can
never interleave bytes mid-transfer on the shared I²C bus. The lock is
also handed out (`lock()`) for drivers that wrap Zephyr's sensor API,
where one logical fetch spans several transfers.

## `Pool` (`Pool.cpp` with `Pool.h`)

Fixed-slab allocator over caller-provided memory (PSRAM in practice):

- `init(mem, blkSize, cnt)` placement-new's a `Block` header per slab and
  threads them into a free list.
- `alloc()` pops a slab under the pool mutex, sets `refs=1`, returns a
  `Frame` owning that ref.
- Release path: `Frame::dec()` → when refs hit 0, the block's `rel`
  callback (set at init) locks the pool mutex and pushes the slab back.
- `left()` counts free slabs — used for the boot log `pool ok left=64`
  and for diagnosing exhaustion (the lossless backpressure signal).

All operations are mutex-guarded and allocation is O(1) — no heap
fragmentation, deterministic worst case, which matters at 200–400 Hz
producer rates.
