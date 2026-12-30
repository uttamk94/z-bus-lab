# 07 — Storage, stubs (BLE/Wi-Fi/Dump) and the shell module

## Storage module — own raw NVS (dedicated partition) + littlefs implemented

`storage/Nvs.h/.cpp` is our own thin wrapper over Zephyr's kvss NVS
engine, mounted on a **dedicated `nvs` partition** (256 KiB carved from
the former `nv` range, `@0x6B0000`; `nv` DB area now `@0x6F0000`,
5.5 MiB, still untouched). API is numeric-ID based
(`init/ok/put(id)/get(id)/del(id)/stats`), mutex-serialized, with
aligned bounce staging for unaligned write sources (some flash paths,
e.g. MCUboot, reject unaligned pointers; reads need no staging).
`storage/Cfg.h/.cpp` (application settings model) binds typed fields
to the central ID registry (`interfaces/Ids.h`:
`Id::FilterWin=1`, `Id::LogLvl=2`): `Cfg::init(Nvs&)` loads values
(or defaults), `save(Nvs&)` writes both IDs; `App` applies them at
boot (filter window at construction, log level via `Log::set()`), and
`zb cfg get|set` (`CfgShell.cpp`) persists via `Nvs::put` and applies
live (`FilterSvc::setWin`, `Log::set`). No Zephyr Settings framework
is used (`CONFIG_SETTINGS` off); the former Settings-owned `storage`
partition was removed entirely (space absorbed by `nv`, now 5.5 MiB).
Verified on hardware:
boot `kv ok` + `cfg ok win=4`, `zb cfg set filter/win 8` → `set ok`,
`zb nvs put 7 hello-raw` → `val=hello-raw` after reboot, `zb nvs
stats` → `free=1040360`.

**NVS ID ownership (collision-proofing):** raw kvss NVS uses numeric
IDs (`uint16_t`) that developers would otherwise hand-pick and collide
on. Rule: **one partition = one owner subsystem**, and all raw IDs for
a partition come from the central registry in `interfaces/Ids.h`
(`enum class Id`) — never magic numbers scattered across modules.
Currently the only raw-kvss user is `storage/Nvs` itself (on the
dedicated `nvs` partition); the future custom DB will own `nv` the
same way. `IStore` (string-key interface) currently has no
implementation; the custom DB will provide one. `Fs` mounts littlefs at `/lfs` on the 512 KiB
`littlefs` partition (auto-formats when blank; shell `zb fs
write|read|rm|ls|info` in `FsShell.cpp`) — write/read/list and reboot
persistence verified on hardware. Zephyr's built-in FS shell
(`CONFIG_FILE_SYSTEM_SHELL=y`) is also enabled: top-level `fs ls/cd/pwd/
mkdir/cat/rm/cp/statvfs/trunc/write` operating on `/lfs`, verified
(`fs mkdir`, `fs statvfs` → 128 blocks of 4096, `fs cat hello.txt`).

### littlefs (`Fs`) implementation details

- **Files:** `modules/storage/include/storage/Fs.h`, `src/Fs.cpp`
  (product code, no shell); handlers in `modules/shell/src/FsShell.cpp`.
- **Mount:** `FS_LITTLEFS_DECLARE_DEFAULT_CONFIG(lfsCfg)` +
  `fs_mount_t{ .type = FS_LITTLEFS, .storage_dev =
  FIXED_PARTITION_ID(littlefs_partition), .mnt_point = "/lfs" }`,
  mounted by `Fs::init()` from `App::init()` (manual mount, not DT
  automount). If the partition has no valid FS, Zephyr's littlefs backend
  **auto-formats** it (`FS_MOUNT_FLAG_NO_FORMAT` is not set) — convenient
  on first boot, but a corrupted FS would also be reformatted silently;
  revisit before production.
- **API (`IFs`):** `init()` mounts once; `read(path, buf, *len)` opens,
  reads up to capacity, returns actual length; `write(path, buf, len)`
  creates/truncates and writes all bytes; `rm(path)` unlinks;
  `info(&total, &free)` via `fs_statvfs`. All ops serialized on an
  internal mutex. Paths are absolute (`/lfs/...`); the shell layer
  joins bare names under `/lfs/`.
- **Configs:** `CONFIG_FILE_SYSTEM=y`,
  `CONFIG_FILE_SYSTEM_LITTLEFS=y`, `CONFIG_FILE_SYSTEM_SHELL=y`
  (depends on `SHELL`), plus existing `CONFIG_FLASH`/`CONFIG_FLASH_MAP`.
- **Shell (both surfaces):** project `zb fs write|read|rm|ls|info`
  (via `Reg::fs`) and Zephyr built-in `fs ls/cd/pwd/mkdir/cat/read/
  write/rm/cp/statvfs/trunc` (top-level, cwd-aware). The Zephyr FS
  shell is part of the `SHELL` subsystem — a production build with
  `CONFIG_SHELL=n` excludes both surfaces.
- **Verified on hardware:** first mount formats and logs `fs ok`;
  `zb fs write hello.txt littlefs-ok`, `zb fs read`, `zb fs ls`
  (`hello.txt 11`), file survives reboot; `fs statvfs /lfs` →
  `blocks 128` (512 KiB / 4 KiB sectors), `fs mkdir testdir` works,
  `fs cat hello.txt` returns the content.
- **Limitations:** 512 KiB total (blocks of 4096 B, metadata overhead
  included), max 4 open files/dirs (Zephyr defaults), whole-file
  read/write API only (no streaming/seek exposed yet).

## Stub modules — present, compile-verified, intentionally inert

These exist so the directory structure, Kconfig symbols, and interfaces
are in place before their phases implement real behavior. Each returns
`-ENOSYS` (or `false`) from every operation and is **off by default**;
enabling them (see chapter 08 verification note) compiles cleanly today.

| Module | Files | Interface | Lands in |
|---|---|---|---|
| `storage/` (Fs part) | `Fs.h/.cpp` | `IFs` | ✅ Implemented: littlefs mount/read/write/rm/info (see above) |
| `ble/` | `BleLink.h/.cpp`, `BleAdv`, `BleConn`, `DataSvc`, `LogSvc` | `ISvc` + `ILink` | ✅ Implemented (Phase 4): advertising/pairing/bonding, DIS/BAS, data + log services — see chapter 11 |
| `wifi/` | `WifiLink.h/.cpp`, `Rest.h/.cpp` | `ISvc` + `ILink` + `IWifi`; `fetch(url,…)` | ✅ Implemented (Phase 5): STA + NVS creds, HTTP/HTTPS GET — see chapter 12 |
| `log/` (Dump part) | `Dump.h/.cpp` | — | Phase 6: coredump export helper (capture itself is Zephyr's coredump subsystem + `CONFIG_DEBUG_COREDUMP_SHELL`). Stub kept intentionally (user decision); not compiled by default (`CONFIG_APP_DUMP=n`) |

Why stubs return errors instead of fake success: a feature accidentally
wired to a stub must fail loudly (`-ENOSYS` in logs/shell output), never
silently pretend to store/send data.

Compile-verification of all stubs: a separate build dir with
`CONFIG_APP_TEMP/STORAGE/BLE/WIFI/DUMP=y` (via `-DEXTRA_CONF_FILE`)
built successfully during Phase 0/1 bring-up.

## Shell module — all test/debug commands live here, nowhere else

Product `.cpp` files contain **no** shell code: no `shell/shell.h`
includes, no `SHELL_CMD_REGISTER`, no file-static `self_` pointers for
handlers. Every handler is in `modules/shell/src/`, compiled only under
`CONFIG_APP_SHELL`, and reaches instances through the registry in
`shell/Reg.h` (`Reg::s160/s280/smax/s04/nvs/bus/filter/poll/pool`), which
`App` populates at init under `#ifdef CONFIG_APP_SHELL`. Production
builds (`CONFIG_APP_SHELL=n`, `CONFIG_SHELL=n`) therefore contain none
of it — measured saving 11,008 B flash (636,004 → 624,996 B) and zero
test strings (`poll inject`, usage texts) in the ELF.

**Class-based handlers:** each area is a class declared in
`shell/Cmd.h` (`SensorCmd`, `CfgCmd`, `LogCmd`, `NvsCmd`, `FsCmd`,
`BusCmd`, `PollCmd`, `FilterCmd`) with a static `run()` entry matching
Zephyr's handler signature; the `ZbRoot` class in `Shell.cpp` owns the
root registration/dispatch. Only `SensorCmd` is stateful — a single
static instance owns the HC04 watch thread (`on_`/`sh_`/`thr_`
members); the rest are stateless.

**One root command:** every app command lives under the single `zb`
command (`SHELL_CMD_REGISTER(zb, …)` in `Shell.cpp`, dispatching to the
per-area handler classes declared in `shell/Cmd.h`). Zephyr's built-in commands
(`i2c`, `gpio`, `log`, `kernel`, …) stay top-level, so project commands
are instantly distinguishable (`app ping` → `command not found`):

```text
zb ping
zb ver
zb log <v|d|i|w|e|c|f>                                  (Shell.cpp)
zb sensor <bmi160|bmi280|max30105|hc04> read           (SensorShell.cpp)
zb sensor hc04 <watch|stop>                           (SensorShell.cpp)
zb cfg <get|set> [filter/win|log/lvl] [val]           (CfgShell.cpp)
zb nvs <put|get|del|stats> [id] [val]                  (NvsShell.cpp)
zb fs <write|read|rm|ls|info> [name] [val]            (FsShell.cpp)
zb bus stats | zb poll inject | zb filter stats       (PipeShell.cpp)
```

Verified interactively over UART (shell build): `zb` prints usage,
`zb ping` → `pong`, `zb poll inject` → raw+filtered logs,
`zb filter stats` in=8 out=8, `zb cfg get` → persisted settings,
`zb sensor bmi280 read` → graceful `-ENODEV` until wiring is fixed.
`zb sensor hc04 watch` prints a distance sample every 5 s from a
background thread (sleep in 100 ms slices so `zb sensor hc04 stop`
responds promptly and joins the thread); user confirmed it working,
including watch→stop→watch restart. Exiting watch: just type
`zb sensor hc04 stop` + Enter at any time (works even mid-line while
prints are flowing). Ctrl+C does **not** stop it — on device Zephyr
shell treats ^C as "cancel current input line" only, and on the host
^C can SIGINT-terminate `idf_monitor` itself (the monitor's own exit
key is Ctrl+]). Verified: partial typing across a watch print still
executes `stop` correctly.

**Interactive-mode rules** (learned from the `hc04 watch` Ctrl+C
incident, reproduced on hardware: ^C killed the host monitor before a
typed `stop` line arrived): repeating modes run on a background thread
with a stop flag, short sleep slices, and `join()` on stop; every such
mode needs its own stop subcommand — never rely on Ctrl+C (device:
line-cancel only; host: can terminate the monitor). Worker-thread
`shell_print` may visually garble prompt/echo but the device input
buffer stays intact. Loops print successes only; failed iterations are
skipped silently (driver/Log already report the error).
