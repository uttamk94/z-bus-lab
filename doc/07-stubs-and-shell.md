# 07 — Stubs (storage/BLE/Wi-Fi/Dump) and the shell module

## Stub modules — present, compile-verified, intentionally inert

These exist so the directory structure, Kconfig symbols, and interfaces
are in place before their phases implement real behavior. Each returns
`-ENOSYS` (or `false`) from every operation and is **off by default**;
enabling them (see chapter 08 verification note) compiles cleanly today.

| Module | Files | Interface | Lands in |
|---|---|---|---|
| `storage/` | `NvDb.h/.cpp`, `Fs.h/.cpp` | `IStore`, `IFs` | Phase 3: NVS record manager on the 5.5 MiB `nv` partition; littlefs on its 512 KiB partition |
| `ble/` | `BleLink.h/.cpp` | `ISvc` + `ILink` | Phase 4: GATT service (data/log notify, config) |
| `wifi/` | `WifiLink.h/.cpp`, `Rest.h/.cpp` | `ISvc` + `ILink`; `fetch(url,…)` | Phase 5: station + HTTPS REST + JSON |
| `log/` (Dump part) | `Dump.h/.cpp` | — | Phase 6: coredump export helper (capture itself is Zephyr's coredump subsystem + `CONFIG_DEBUG_COREDUMP_SHELL`) |

Why stubs return errors instead of fake success: a feature accidentally
wired to a stub must fail loudly (`-ENOSYS` in logs/shell output), never
silently pretend to store/send data. Their constructors also follow the
house pattern (file-static `self_` where a shell command will need the
instance later — storage/ble/wifi have none yet).

Compile-verification of all stubs: a separate build dir with
`CONFIG_APP_TEMP/STORAGE/BLE/WIFI/DUMP=y` (via `-DEXTRA_CONF_FILE`)
built successfully during Phase 0/1 bring-up.

## Shell module (`modules/shell/Shell.cpp`)

Registers one command group, `app`, on Zephyr's shell subsystem
(transport: UART0 via the overlay's `zephyr,shell-uart`):

| Command | Behavior |
|---|---|
| `app ping` | prints `pong` (liveness smoke test) |
| `app ver` | prints `z-bus-lab <CONFIG_BOARD>` |
| `app log <v\|d\|i\|w\|e\|c\|f>` | sets the runtime Log filter (chapter 04), then emits a verbose test line |

The handler is a single `cmdApp` function dispatching on `argv[1]`;
`SHELL_CMD_REGISTER(app, NULL, "app commands", cmdApp)` at file scope.
Per-module commands (`bmi160 read`, `poll inject`, `filter stats`,
`bus stats`, plus Zephyr's own `i2c …` / `gpio …`) are registered by
their own modules next to the code they control — the `shell/` module
stays a thin, app-level command surface by design.

Verified interactively over UART:
`app ping` → `pong`; `app log v` → verbose line appears immediately,
`app log i` restores the default filter.
