# Measurement methodology

## Timing

- Timebase: `hal_micros()`, a free-running microsecond counter.
  - STM32Cube: DWT cycle counter / `SystemCoreClock`.
  - ESP-IDF: `esp_timer_get_time()`.
  - CH32 NoneOS: SysTick 1 ms software tick (1 ms resolution).
  - Arduino: `micros()`.
- Each round runs at least `BENCH_MIN_MS` (default 250 ms) of work.
  Iterations are auto-calibrated; the measurement is the **best of 5**
  rounds to suppress interrupt/scheduler noise.
- Results are work units per microsecond, which equals Mops/s or MB/s.
- Interrupts stay enabled. The suite measures the firmware as it would run
  in practice, not a bare-metal ideal.

## Rules

- Same benchmark C sources for every backend.
- Same compiler optimisation for every target: `-O2` (PlatformIO appends
  project flags after framework flags; verify with `pio run -v`).
- No floating-point printf: values are formatted with integer math, so
  newlib-nano builds report the same numbers.
- Buffers are file-scope, warm in SRAM; flash wait states and caches remain
  as configured by the platform defaults.
- Every benchmark perturbs an input per iteration so the compiler cannot
  hoist the loop. Library calls (`memcpy`, `memset`) go through a volatile
  function pointer to prevent inlining.

## What the numbers mean

| Metric | Meaning |
|---|---|
| `Mops/s` | abstract operations/s; the work-unit count is documented in each benchmark's source (e.g. `int_alu` = 7 ops/iter) |
| `MB/s` | bytes/s over 10^6 (equals bytes/us) |
| `MMAC/s` | multiply-accumulate/s |
| `Mcalls/s` | API or register calls/s |

Cross-core comparisons are indicative, not cycle-accurate: clock trees,
flash wait states, caches, FPU presence and compiler versions all differ.
Compare within a family for hard numbers, and across families for order of
magnitude.

## Device inventory

Before results, the same integer formatter prints `CFG` lines: chip, revision,
SDK version, notable hardware features, flash/RAM/PSRAM sizes, free heap and
UID/MAC. Sizes come from the SDK at runtime where possible, otherwise from the
env (`BENCH_FLASH_BYTES`, `BENCH_RAM_BYTES`). This lets results carry the
hardware context they were measured on.

## Multicore

`int_alu_1c` and `int_alu_mt` use the same ALU workload. Workers are pinned to
distinct cores (`xPortGetCoreID()` decides placement), so `int_alu_mt` is the
aggregate rate of N cores running concurrently. `efficiency` is
`aggregate / (single * cores)` in percent; values near 100% mean linear
scaling, below 100% indicates shared-resource (bus/flash/cache) contention.

## Peripherals and control math

- `adc` reads `BENCH_ADC_PIN` in a tight loop with the vendor API. It measures
  sample throughput including API overhead, not analog accuracy. Pin mapping:
  ESP32 `BENCH_ADC_PIN`, STM32 PA0/ADC1_IN0, CH32 PA1 (V003) or PA0 (V20x/V30x).
- `dac` writes an 8-bit ramp in a tight loop (scaled to 12 bit where needed).
  Supported: ESP32 classic (GPIO25/26), STM32F446 (PA4), CH32V307 (PA4).
  There is no DAC on ESP32-S3/C3, STM32F411, CH32V003/V203.
- Op-amps are not exposed by the SDKs of the current board set (F4 has none,
  CH32 NoneOS has no OPAMP driver), so there is no op-amp benchmark yet.
- `pwm_update` measures duty-write call rate; `pwm_max_freq` probes the highest
  frequency the vendor API accepts at 8-bit resolution. No external load.
- `pid` and `foc` are pure control-math workloads (PID loop, Clarke/Park,
  inverse Park, SVPWM centering). They compare control-loop budget across MCUs
  without requiring motor hardware.

## Known pitfalls

- CH32 SysTick timing has 1 ms resolution. Short rounds are stretched to the
  budget, so the relative error stays below ~0.5%.
- CH32V003 (2 KiB RAM) runs reduced sizes: `BENCH_MATMUL_N=6`,
  `BENCH_MEM_BYTES=128`, `BENCH_CRC_BYTES=128`, no CRC table.
- ESP32 classic and S3 have single-precision FPUs; C3 has none. `float_*`
  results are not comparable between them.
- Arduino `digitalWrite` includes safety/mapping overhead; `gpio_fast` uses
  direct registers (ODR XOR / GPIO W1TS/W1TC / OUTDR XOR).
- USB-CDC consoles need the host to be attached before output is visible.
  ESP32-S3/C3 and the STM32 Arduino envs use USB CDC; firmware waits up to
  10 s for the host. ESP32 classic, STM32Cube native and CH32 use UART.
- CH32V003 also sets `BENCH_SMALL_FLASH=1`: `float_trig` (libm) and `sqrtf`
  are omitted to fit 16 KiB flash. Its `float_arith` reports 7 work units and
  is not directly comparable to the full variant.

## Adding a benchmark

1. Add a `void bench_xxx(void)` in `lib/bench/src/`.
2. Use `bench_ops_per_us(fn, ctx, work_per_iter)`; keep the body
   `void fn(void *ctx, uint32_t iters)`.
3. Report with `bench_report("name", "metric", value, "unit")`.
4. Call it from `bench_main()` in `bench_suite.c` under the right group.
