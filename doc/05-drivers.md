# 05 — Sensor drivers (Phase 1)

Folder: `modules/drivers/` (`Bmi160`, `Bmi280`, `Max30105`), plus
devicetree nodes in the board overlay and custom bindings in
`z-bus-lab/dts/bindings/zb,bmi280.yaml` / `zb,max30105.yaml`.
All three implement `ISensor` (`read(Sample&)` + `name()`). Their shell
commands (`bmi160|bmi280|max30105 read`) live in
`modules/shell/src/SensorShell.cpp` (chapter 07) and reach instances via
the `Reg` registry — driver files contain no shell code. Each driver is
Kconfig-gated (`CONFIG_APP_BMI160` etc.).

## Bus and addresses (current wiring)

All on I2C0, board-default pins **GPIO1=SDA / GPIO2=SCL** (the pinctrl
was briefly remapped to GPIO8/GPIO9 during bring-up debugging, then
reverted — see below):

| Sensor | Address | Note |
|---|---|---|
| BMI160 | 0x68 | SDO grounded |
| BMI280 | 0x68 | Module has **no SDO pin** (SDO grounded on-module); CS tied to 3V3 for I²C mode. When BMI160 is also fitted it must move to 0x69 (SDO high) to avoid collision |
| MAX30105 | 0x57 | Fixed address |

## `Bmi160` — wraps Zephyr's sensor driver

Zephyr already ships a BMI160 driver (`CONFIG_BMI160`), so ours is a thin
adapter: `sensor_sample_fetch()` (Zephyr 4.3 signature: device only), then
`sensor_channel_get()` for accel X/Y/Z, gyro X/Y/Z, die temperature,
converted from `sensor_value` to float (`val1 + val2·1e-6`). The fetch
runs under the shared I2C bus lock (`I2c::lock()`) because one fetch spans
several bus transfers. Config: `CONFIG_BMI160_TRIGGER_NONE=y` (polling,
no trigger thread), DT node `compatible = "bosch,bmi160"`.

## `Bmi280` — custom raw I2C driver

No upstream Zephyr driver exists (BMI270's driver needs a config-file
upload that BMI280 doesn't use). Sequence in the constructor:

1. Read chip ID register `0x00`, log it, expect `0x24` (failures log
   `no chip` / `bad id` and mark the driver not-ready — boot continues)
2. Soft reset (`0xB6` to CMD `0x7E`), 2 ms settle
3. Configure: accel/gyro ODR + bandwidth (`0xA7` to `0x40`/`0x42`),
   ranges ±4 g (`0x41`) / ±500 dps (`0x43`), power on accel+gyro+temp
   (`0x1C` to PWR_CTRL `0x7D`)
4. `read()`: one 18-byte burst from `0x12` (accel×3, gyro×3, temp regs),
   little-endian decode, scaling accel → m/s², gyro → rad/s, temp via
   `23.875 + raw12·396.8/4096` (12-bit signed)

## `Max30105` — custom raw I2C FIFO driver

Also no upstream driver (MAX30101's differs). Constructor: part-ID probe
(reg `0xFF` = `0x15`), reset, FIFO config (sample averaging + rollover),
multi-LED mode (`0x07`) with slot mapping IR/red/green
(`R_MODE1=0x12`, `R_MODE2=0x03`), SpO2 config (4096 nA range, 100 sps,
411 µs pulse → `0x27`), LED currents. `read()` checks FIFO write≠read
pointer (else `-EAGAIN`), bursts 9 bytes per sample from `FIFO_DATA`,
masks 18-bit values → `v[0..2]` = IR/red/green raw counts.
HR/SpO2 estimation is deliberately **not** in the driver — it's a Phase 2+
DSP step (see chapter 06).

## `Hc04` — HC-SR04 ultrasonic distance (Zephyr driver wrap)

Not a bus device: two GPIOs, no I²C/SPI. Protocol: pulse Trig high
≥10 µs → module emits an 8-cycle 40 kHz burst → Echo goes high for the
sound round-trip time (`distance = width × ~340 m/s ÷ 2`; Zephyr driver
uses 171 mm/ms and a 10 ms echo timeout, capping range ≈1.7 m).
Wrapper `Hc04` (like `Bmi160`) calls `sensor_sample_fetch` +
`SENSOR_CHAN_DISTANCE` → `Sample{id=4, n=1, v[0]=distance m}`.
Wiring (5 V module variant): VCC→5V pin, GND→GND, Trig→GPIO4,
Echo→GPIO5 **through a 1 kΩ/2 kΩ divider to GND** (Echo is 5 V logic;
ESP32-S3 pins are not 5 V tolerant). Measurement cycle should stay
≥60 ms between triggers (datasheet guidance; the Poll scheduler will
enforce this). Shell: `zb sensor hc04 read` for one sample, or
`zb sensor hc04 watch` for a background thread printing a sample every
5 s (`zb sensor hc04 stop` joins it; shell stays responsive meanwhile,
and watch can be restarted after stop; Ctrl+C does not stop watch —
see doc/07). Failed reads during watch are skipped silently (the
driver logs echo timeouts itself). Verified on hardware: driver inits
(`hc04 ok`); with no object in range the module's ~38 ms timeout pulse
reads back as a bogus ~5.8 m, and with an object held in front reads
were stable at 0.049–0.053 m over three samples (±3 mm repeatability).
The hand distance was confirmed by the user as within 7 cm, matching
the readings — ranging verified end-to-end. The 5 s `watch` mode was
also hardware-tested (repeated samples, clean stop, restart) and
confirmed working by the user.

## Bring-up status (honest state)

As of writing: BMI280 is wired (3V3/GND/CS→3V3, SDA→GPIO1, SCL→GPIO2)
but does **not ACK** — `i2c scan i2c@60013000` finds 0 devices at any
address, in both pin orders tried, and module VCC once measured ~0.45 V,
pointing at loose Dupont contacts. All drivers handle this gracefully
(`not ready`/`no chip` warnings, shell `read fail -19`/`-ENODEV`).
Resume steps are recorded in the project skill: reseat firmly, confirm
steady 3.3 V at the module while wiggling, rescan, then `bmi280 read`.

Debug aids left enabled for this: `CONFIG_I2C_SHELL`
(`i2c scan/read/write …`), `CONFIG_GPIO_SHELL` (toggle pins to continuity-
check wiring with a multimeter).
