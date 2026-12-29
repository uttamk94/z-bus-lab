# 11 — BLE module (Phase 4)

Folder: `modules/ble/` — Zephyr Bluetooth host, peripheral role.
Implemented: link lifecycle (init/advertising/connection/Just Works
pairing with bonding), standard DIS/BAS services, custom data
service (Bus → notify) and log service (live stream + stored-log
file transfer). Shell `zb ble stats` shows all counters.

## Partition: `btset` (bonding keys)

Zephyr persists SMP bonding keys via `CONFIG_BT_SETTINGS` + the
Settings NVS backend, which requires its own flash partition
(`FIXED_PARTITION_ID(storage_partition)` in `settings_nvs.c` — hence
the node label `storage_partition` in the overlay, `label = "btset"`).
64 KiB carved from littlefs by user decision: littlefs 512→448 KiB,
`btset` at `0x6A0000`. One partition = one owner: BT subsystem owns
`btset`; app storage stays on raw kvss (`nvs` partition) — the Settings
framework is used *only* as the BT key store. Note: resizing littlefs
reformats it on first mount after the change (block count changed).

## Classes

- `BleLink` (`BleLink.h/.cpp`) — `ISvc`+`ILink` lifecycle. `init()`:
  `bt_enable()`, then `settings_load()` (Zephyr sample order — see
  crash note below), BAS level 100 placeholder, register connection
  callbacks. `start()`: advertising + service threads. The generic
  `ILink::send()` remains `-ENOSYS` (raw byte sending is superseded
  by the per-characteristic notify paths in DataSvc/LogSvc).
- `BleAdv` (`BleAdv.h/.cpp`) — advertising data (flags, DIS/BAS UUID16
  list, complete name "z-bus-lab" in scan response), start/stop,
  auto-restart handled by `BleConn` on disconnect.
- `DataSvc` (`DataSvc.h/.cpp`) — Bus subscriber → DATA notify thread
  (`bdata`), CCCD-gated, drop/sent counters.
- `LogSvc` (`LogSvc.h/.cpp`) — live log fan-out queue + CTRL/FILE
  characteristics, `blog` thread (also runs file transfers).
- `BleConn` (`BleConn.h/.cpp`) — `bt_conn_cb` + `bt_conn_auth_cb`
  registration; on connect: ref conn, record peer address. Pairing is
  **central-driven** (phone initiates; an earlier forced
  `bt_conn_set_security(L2)` on connect was removed — it races
  central-initiated SMP). Auth: `pairing_confirm` accepts — **Just
  Works, no PIN** (no passkey entry/display callbacks registered, so
  host capability is NoInputOutput). `security_changed` logs
  level/err and deletes a stale bond via `bt_unpair()` on
  `PIN_OR_KEY_MISSING` (peer lost its keys). Single connection assumed.

Config (`modules/ble/Kconfig` + `prj.conf` BLE group): `APP_BLE`
selects `BT`, `BT_PERIPHERAL`, `BT_SMP`, `BT_DIS`, `BT_BAS`,
`BT_SETTINGS`, `SETTINGS`; `CONFIG_SETTINGS_NVS=y` lives in
`prj.conf` (choice symbol — cannot be `select`ed). Device name,
`BT_ATT_PREPARE_COUNT=5`, `BT_KEYS_OVERWRITE_OLDEST=y`,
`SYSTEM_WORKQUEUE_STACK_SIZE=4096`, `BT_RX_STACK_SIZE=4096` (see
crash lesson 2).

## Crash lessons (first boots)

1. First boot crashed on `sysworkq` (inst fetch prohibited) right
   after `bt_gatt: Failed to save Database Hash (err -2)`. Two fixes
   applied together (not isolated): (1) `settings_load()` **after**
   `bt_enable()` (Zephyr peripheral-sample order — settings backend
   must exist before the GATT db-hash save attempted by host work);
   (2) system workqueue stack 2048→4096 (settings→NVS write call
   chain on ESP32 is deep). After fixes: `ble ok`, `advertising on`,
   `zb ble stats` → adv=1.
2. **Pairing failure on phone (popup → confirm → disconnect):**
   reproduced from a Linux host acting as central (BlueZ D-Bus agent):
   device logged `security lvl=2 err=0` then crashed on BT RX WQ
   (load prohibited in context restore). Root cause: all BT callbacks
   — plus SMP ECC and key saving — run on the BT RX thread, whose
   default stack is only 1200 B; our callbacks call `Log::i` (deep
   formatting chain) and settings save added more depth → overflow
   corrupted the thread context *after* pairing succeeded, so the
   phone saw a disconnect mid-pairing. Fix:
   `CONFIG_BT_RX_STACK_SIZE=4096` (Kconfig help explicitly warns the
   default only suffices for trivial callbacks). Also fixed in the
   same cycle: advertising flag desync (Zephyr stops legacy
   advertising on connect; restart is now *deferred* via delayable
   work — immediate restart in the disconnect callback fails
   `-ENOMEM`).

## Standard services status

- DIS (0x180A): Zephyr built-in, active.
- BAS (0x180F): Zephyr built-in, level fixed 100 (placeholder — no
  battery hardware on DevKitC; real source decision pending).
- HRS (0x180D): **deferred** — needs HR estimation DSP on MAX30105
  data (Phase 2+), not built yet. Raw PPG will ride the data service.

## Custom services (implemented + host-verified)

128-bit UUIDs `12345678-1234-5678-1234-56789abcdefN`:

| UUID | Name | Properties | Purpose |
|---|---|---|---|
| …f0 | Data service | — | derived-data service |
| …f1 | DATA | notify | binary frame (below) |
| …f2 | Log service | — | live + stored logs |
| …f3 | LOG | notify | live log lines (text) |
| …f4 | CTRL | read/write | control + status (below) |
| …f5 | FILE | notify | stored log lines `[seq] text` |

- **DATA payload** (little-endian): `[id u8][seq u32][ts32 u32][len u8]
  [len bytes payload]` — 10-byte header + raw frame payload (floats
  for current producers). Source: `DataSvc` Bus subscriber thread;
  frames arriving while unsubscribed count as drops. Payload larger
  than MTU−3 is dropped (never truncated — binary integrity).
- **CTRL write**: `[1]` live on, `[0]` live off, `[2][seq u32 LE]
  [count u16 LE]` request stored-log transfer (count 0 = all remaining).
- **CTRL read** (23 B): `[liveOn][liveSub][fileSub][lastSeq u32]
  [count u32][liveSent u32][liveDrop u32][fileSent u32]`.
- **Live logs**: `LogBack` fan-out (`logLiveAttach` in `LogStore.h`)
  shares the exact formatted lines that get stored; `LogSvc` copies
  each line into a pooled frame (queue 16) — gated by liveOn +
  CCCD subscription, drops counted (pool/queue/notify failures).
  Lines longer than MTU−3 are truncated to fit.
- **File transfer**: `LogStore::readFrom(seq, maxCnt, cb)` (seq-cursor
  walk added for this) streams `[seq] text` notifications at 15 ms
  pacing with one retry; executed on the `blog` thread, never on
  BT RX (CTRL write only records the request).

### MTU lessons (found by host E2E test)

- Nobody negotiated MTU initially (stuck at 23): all 38-B data frames
  and ~70-B log lines failed `bt_gatt_notify` (`bt_att: No ATT
  channel for MTU …`). Fix: peripheral initiates exchange on connect
  via work item → `bt_gatt_exchange_mtu`. Requirements discovered the
  hard way: (a) needs `CONFIG_BT_GATT_CLIENT=y` (link error
  otherwise); (b) passing `NULL` params **crashes** in `gatt_mtu_rsp`
  (null `func` deref on RX thread) — always pass a real
  `bt_gatt_exchange_params` with `.func` set. Negotiated MTU with the
  Linux host was 65 (host caps RX) — phones typically allow 247+.
  Payloads are capped to `bt_gatt_get_mtu(conn)-3` everywhere.

## Remaining (planned later)

- Log stream encryption requirement (deferred by user decision).
- Data-service config-write characteristic (rate/subscription mask).
- HRS when HR DSP exists; BAS real level source.

Verified on hardware: build 0 warnings (FLASH 934,428 B — BT stack
≈+225 KiB), boot logs `ble ok` + `advertising on`, `zb ble stats`
adv=1 conn=0, littlefs write/read/ok after resize. Pairing verified
from a Linux host as central (BlueZ): Just Works pairing completes
(`security lvl=2 err=0`; debug build showed
`smp_pairing_complete status 0x0`), bond persists in `btset` across
reflash/reboot (reconnect encrypts at lvl=2; host `Pair()` then
reports AlreadyExists), clean disconnect (`reason=19`) followed by
deferred re-advertising (verified by a second connect). DIS/BAS
characteristics enumerated by the host. **Phone (nRF Connect) also
verified by user: connected and bonded successfully** after the RX
stack fix — the original pairing failure was the crash above.
Custom services E2E-verified from a Linux BLE central (bleak):
subscribed DATA/LOG/FILE, `zb poll inject` → 8 DATA binary frames +
16 live LOG lines received (drop=0), CTRL file request → 5 stored
lines received; on-device `zb ble stats`: `data sent=8 drop=0 live
sent=16 drop=0 file=5`. **Phone (nRF Connect) custom-service test
also verified by user: "its working"** — DATA/LOG/FILE subscriptions
and CTRL writes work from the phone.
