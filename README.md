# z-bus-lab
Modular Zephyr RTOS firmware architecture for ESP32-S3 demonstrating concurrent I2C, SPI, and UART communication, Devicetree hardware abstraction, and RTOS synchronization primitives.

z-bus-lab is a modular embedded firmware project built on Zephyr RTOS targeting the ESP32-S3. It demonstrates practical, production-style implementations of on-board serial communication protocols (I2C, SPI, and UART) using Zephyr's Device Driver Model, custom Devicetree overlays, and multi-threaded synchronization.

```sh
build command 
~/zephyrproject$ source ~/zephyr-env/bin/activate
(zephyr-env) ~/zephyrproject$ west build -p always -b esp32s3_devkitc/esp32s3/procpu z-bus-lab
(zephyr-env) ~/zephyrproject$ west flash
(zephyr-env) ~/zephyrproject$ west espressif monitor
```

memory mapping report generation

Run from the workspace root after a normal build. This prints a per-symbol,
per-file memory tree (bytes, %, address) and writes `build/ram.json` and
`build/rom.json`.

```sh
west build -t footprint      # RAM + ROM reports together
west build -t ram_report     # RAM only
west build -t rom_report     # ROM/flash only
```

Save the report to a file:

```sh
west build -t footprint > memory_report.txt
```

Note: the linker memory map (`build/zephyr/zephyr.map`, sections/symbols at
addresses) is generated automatically on every build, no command needed.

