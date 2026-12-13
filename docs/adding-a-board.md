# Adding a board

## 1. Add an env

Create or extend `boards/<family>.ini`:

```ini
[env:myboard-native]
extends = bench
platform = ststm32
board = my_board_id
framework = stm32cube
build_flags =
    ${bench.build_flags}
    -DPLATFORM_STM32
    -DBENCH_USE_NATIVE_MAIN
    -DBENCH_BACKEND_STM32CUBE
    -DBENCH_BACKEND_NAME=\"stm32cube\"
    -DBENCH_BOARD_NAME=\"myboard\"
```

Required macros:

- exactly one `BENCH_USE_NATIVE_MAIN` or `BENCH_USE_ARDUINO_MAIN`
- exactly one `BENCH_BACKEND_ESPIDF`, `BENCH_BACKEND_ARDUINO`,
  `BENCH_BACKEND_STM32CUBE`, `BENCH_BACKEND_CH32_SDK`
- `BENCH_BOARD_NAME=\"...\"`, `BENCH_BACKEND_NAME=\"...\"`
- `PLATFORM_*` for the arch

## 2. Provide backend specifics

### STM32Cube (`hal_stm32cube.c`)

Only F411xE and F446xx clock trees are implemented. For another family:

- add a PLL/APB/latency branch in `clock_init()`
- set UART macros in the env: `BENCH_UART_IS_USART1/2`,
  `BENCH_UART_GPIO`, `BENCH_UART_GPIO_CLK_ENABLE`, `BENCH_UART_TX_PIN`,
  `BENCH_UART_RX_PIN`, `BENCH_UART_AF`
- set `BENCH_GPIO_PORT`, `BENCH_GPIO_PIN_NUM`,
  `BENCH_GPIO_CLK_ENABLE`

### CH32 NoneOS (`hal_ch32_sdk.c`)

- `BENCH_CH32_IS_V003=1` selects the V003 SysTick/UART path, otherwise the
  V20x/V30x register layout is used.
- UART1 pins are fixed: PD5 (V003) or PA9 (V203/V307).
- `BENCH_GPIO_PORT`, `BENCH_GPIO_PIN_NUM` and `BENCH_GPIO_CLK` select the
  bench GPIO and its APB2 clock bit.

### Arduino (`hal_arduino.cpp`)

- `BENCH_SERIAL` selects the console object (`Serial`, `Serial1`, ...).
- `BENCH_SERIAL_WAIT_MS` waits for a USB-CDC host (use ~10000 with CDC).
- `BENCH_GPIO_PORT` and `BENCH_GPIO_PIN_NUM` enable the register-level
  toggle path on STM32; ESP32 uses the IDF GPIO register API.

## 3. Verify

```sh
pio run -e myboard-native
python3 scripts/run_bench.py -e myboard-native
```

If the board cannot run the full suite (small RAM/flash), reduce
`BENCH_MATMUL_N`, `BENCH_MEM_BYTES`, `BENCH_CRC_BYTES`, or set
`BENCH_SMALL_RAM=1` (drops the CRC table benchmark), as done for CH32V003.
