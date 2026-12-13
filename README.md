# mcu-benchmarks

Cross-MCU benchmark workspace for computing and peripheral performance.
One PlatformIO project, one env per (board, software stack), one shared
benchmark suite. Native vendor SDKs are the baseline; Arduino core builds of
the *same* suite exist for A/B comparison of framework overhead.

## Layout

```
platformio.ini          workspace config, defaults
boards/                 env definitions grouped by MCU family
lib/bench/              portable benchmark suite + harness (pure C)
  include/bench.h       suite API
  include/hal.h         platform HAL contract
  src/                  compute / memory / matmul / crc32 / gpio benches
src/
  main_native.c         native entry (main() or app_main())
  main_arduino.cpp      Arduino entry (setup/loop)
  hal_arduino.cpp       Arduino backend (ESP32/SAMD/STM32/CH32...)
  hal_esp32_idf.c       ESP-IDF backend
  hal_stm32cube.c       STM32Cube HAL backend (F411/F446)
  hal_ch32_sdk.c        WCH NoneOS SDK backend (CH32V003/V203/V307)
scripts/run_bench.py    build + flash + capture -> results/raw/<env>.csv
scripts/compare.py      pivot results -> results/summary.md
```

Only the backend selected by `-DBENCH_BACKEND_*` compiles; the other HAL
translation units are empty. This keeps one source tree valid for every
framework, including ESP-IDF (which does not support `build_src_filter`).

## Envs

| Board | Native | Arduino |
|---|---|---|
| ESP32 DevKitC (classic) | `esp32dev-idf` | `esp32dev-arduino` |
| ESP32-S3 N16R8 (16M flash/8M PSRAM) | `esp32s3-idf` | `esp32s3-arduino` |
| ESP32-C3-DevKitM-1 | `esp32c3-idf` | `esp32c3-arduino` |
| WeAct Black Pill F411CE | `blackpill-f411-stm32cube` | `blackpill-f411-arduino` |
| Nucleo-F446RE | `nucleo-f446-stm32cube` | `nucleo-f446-arduino` |
| CH32V003F4P6 | `ch32v003-sdk` | `ch32v003-arduino` |
| CH32V203C8T6 | `ch32v203-sdk` | `ch32v203-arduino` |
| CH32V307VCT6 | `ch32v307-sdk` | `ch32v307-arduino` |

Pinned platforms: ststm32 20.1.0, pioarduino/espressif32 54.03.20
(IDF 5.4, Arduino core 3.x), and the CH32V platform at commit `5e0674e`.
See `boards/*.ini`.

## Quickstart

```sh
export PATH="$HOME/.platformio/venv/bin:$PATH"

pio run -e esp32dev-idf -t upload
pio device monitor -e esp32dev-idf

# or build+flash+capture in one step
python3 scripts/run_bench.py -e esp32dev-idf -e esp32dev-arduino
python3 scripts/compare.py        # -> results/summary.md
```

Console transport per env:

- ESP32 classic: UART0 bridge (all envs).
- ESP32-S3/C3 Arduino envs: native USB CDC (`ARDUINO_USB_CDC_ON_BOOT`).
- ESP32-S3/C3 ESP-IDF envs: UART0. Switching IDF's console to
  USB Serial/JTAG needs `sdkconfig.defaults`; PlatformIO's `custom_sdkconfig`
  option only applies to the Arduino framework here.
- STM32 Arduino envs: USB CDC (`Serial`); STM32Cube native envs: hardware UART.
- CH32: UART1 (PD5 on V003, PA9 on V203/V307).

USB-CDC firmware waits up to 10 s for the host to open the port
(`BENCH_SERIAL_WAIT_MS`). If upload and monitor must use different ports,
set `upload_port` / `monitor_port` in the env. `pio device list` shows
candidates.

STM32Cube native and CH32 NoneOS do not wire up a USB device stack, so those
envs stay on UART. Enabling CDC there means adding a USB backend; the HAL
interface already isolates it to the console functions.

## Output contract

Firmware prints CSV lines over the console:

```
CFG,board,esp32-s3-n16r8
CFG,backend,arduino
CFG,arch,esp32
CFG,cpu_hz,240000000
CFG,cpu_cores,2
CFG,chip,ESP32-S3
CFG,sdk,...
CFG,features,wifi|bt|ble|emb_psram
CFG,chip_rev,0
CFG,flash_bytes,16777216
CFG,ram_bytes,...
CFG,psram_bytes,8388608
CFG,heap_free,...
CFG,uid,0x3c0f02d46c60
RESULT,int_alu,throughput,111.432,Mops/s
...
BENCH_END
```

`run_bench.py` stops the monitor at `BENCH_END` and stores the rows.

## Benchmarks

- `int_alu`, `int_div` — integer throughput, division included
- `int_alu_1c`, `int_alu_mt` — single-core vs multi-core aggregate throughput
  and scaling efficiency (ESP32 dual-core targets)
- `float_arith`, `float_trig` — FPU/soft-float throughput
- `bitops` — popcount / count-leading-zeros
- `pid`, `foc` — real-world motor-control math: PID loop and FOC/SVPWM update
- `memcpy`, `memset` — SRAM bandwidth
- `matmul` — 16x16 int32 MAC throughput (6x6 on CH32V003)
- `crc32_bitwise`, `crc32_table` — checksum throughput
- `gpio_api`, `gpio_fast` — GPIO toggle call rate (framework API vs register)
- `adc` — ADC sample rate (ESP32, STM32 PA0/ADC1_CH0, CH32 ADC1)
- `dac` — DAC update rate (ESP32 classic GPIO25/26, STM32F446 PA4,
  CH32V307 PA4)
- `pwm_update` — PWM/LEDC duty-update rate (ESP32)
- `pwm_max_freq` — highest 8-bit PWM frequency (ESP32 LEDC)

Device inventory is printed as `CFG` lines before results: chip, revision,
SDK version, features, flash/RAM/PSRAM size, free heap and UID/MAC.

See `docs/methodology.md` for the measurement rules and known pitfalls, and
`docs/adding-a-board.md` for adding targets.
