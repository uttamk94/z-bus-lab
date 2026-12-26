# 07 — Storage, stubs (BLE/Wi-Fi/Dump) and the shell module

## Storage module — plain Zephyr NVS + littlefs implemented

`storage/Nvs.h/.cpp` is a thin wrapper over Zephyr's kvss NVS mounted on
the **`storage` partition** (256 KiB, `FIXED_PARTITION_*` macros, sector
size from flash page info): `init/ok/put(id)/get(id)/del(id)/stats` by
numeric ID, all ops serialized on an internal mutex, shell commands
`nvs put|get|del|stats <id> [val]`. `put()` stages unaligned sources
through a 4 KiB aligned bounce buffer (some flash paths, e.g. MCUboot,
reject unaligned source pointers; reads need no staging). Verified on hardware: boot logs
`nvs ok`, `nvs stats` → `free=257032`, put/get round-trip, and the value
survives a reboot. By user decision the custom record layer/`NvDb`
design was dropped: the 5.5 MiB `nv` partition stays **untouched** for
the future custom database (designed later), and `IStore` currently has
no implementation. `Fs` mounts littlefs at `/lfs` on the 512 KiB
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
| `ble/` | `BleLink.h/.cpp` | `ISvc` + `ILink` | Phase 4: GATT service (data/log notify, config) |
| `wifi/` | `WifiLink.h/.cpp`, `Rest.h/.cpp` | `ISvc` + `ILink`; `fetch(url,…)` | Phase 5: station + HTTPS REST + JSON |
| `log/` (Dump part) | `Dump.h/.cpp` | — | Phase 6: coredump export helper (capture itself is Zephyr's coredump subsystem + `CONFIG_DEBUG_COREDUMP_SHELL`) |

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
`shell/Reg.h` (`Reg::s160/s280/smax/nvs/bus/filter/poll/pool`), which
`App` populates at init under `#ifdef CONFIG_APP_SHELL`. Production
builds (`CONFIG_APP_SHELL=n`, `CONFIG_SHELL=n`) therefore contain none
of it — measured saving 11,008 B flash (636,004 → 624,996 B) and zero
test strings (`poll inject`, usage texts) in the ELF.

**One root command:** every app command lives under the single `zb`
command (`SHELL_CMD_REGISTER(zb, …)` in `Shell.cpp`, dispatching to the
per-area handlers declared in `shell/Cmd.h`). Zephyr's built-in commands
(`i2c`, `gpio`, `log`, `kernel`, …) stay top-level, so project commands
are instantly distinguishable (`app ping` → `command not found`):

```text
zb ping
zb ver
zb log <v|d|i|w|e|c|f>                                  (Shell.cpp)
zb sensor <bmi160|bmi280|max30105> read               (SensorShell.cpp)
zb nvs <put|get|del|stats> [id] [val]                 (NvsShell.cpp)
zb bus stats | zb poll inject | zb filter stats       (PipeShell.cpp)
```

Verified interactively over UART (shell build): `zb` prints usage,
`zb ping` → `pong`, `zb poll inject` → raw+filtered logs,
`zb filter stats` in=8 out=8, `zb nvs get 1` → persisted value,
`zb sensor bmi280 read` → graceful `-ENODEV` until wiring is fixed.
