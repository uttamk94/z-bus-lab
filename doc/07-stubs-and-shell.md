# 07 — Storage, stubs (BLE/Wi-Fi/Dump) and the shell module

## Storage module — plain Zephyr NVS implemented; `Fs` still stub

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
no implementation. `Fs` (littlefs) remains an `-ENOSYS` stub.

## Stub modules — present, compile-verified, intentionally inert

These exist so the directory structure, Kconfig symbols, and interfaces
are in place before their phases implement real behavior. Each returns
`-ENOSYS` (or `false`) from every operation and is **off by default**;
enabling them (see chapter 08 verification note) compiles cleanly today.

| Module | Files | Interface | Lands in |
|---|---|---|---|
| `storage/` (Fs part) | `Fs.h/.cpp` | `IFs` | Phase 3: littlefs on its 512 KiB partition |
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

| File | Commands |
|---|---|
| `Shell.cpp` | `app ping` → `pong`; `app ver`; `app log <v\|d\|i\|w\|e\|c\|f>` sets runtime Log filter (chapter 04) |
| `SensorShell.cpp` | `bmi160|bmi280|max30105 read` via `Reg` sensor pointers |
| `NvsShell.cpp` | `nvs put|get|del|stats <id> [val]` via `Reg::nvs` |
| `PipeShell.cpp` | `bus stats`, `filter stats`, `poll inject` (synthetic frame generation lives here — test code, not in `Poll`) |

Verified interactively over UART (shell build): all commands above work
as before the move (`poll inject` → raw+filtered logs, `filter stats`
in=8 out=8, `nvs get 1` → persisted value, `bmi280 read` → graceful
`-ENODEV` until wiring is fixed).
