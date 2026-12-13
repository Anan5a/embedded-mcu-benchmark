# Repo notes for AI-assisted work

Cross-MCU benchmark workspace. Read README.md first; methodology lives in
docs/methodology.md.

## Build / verify

```sh
export PATH="$HOME/.platformio/venv/bin:$PATH"
pio run -e <env>              # build
python3 scripts/run_bench.py -e <env>   # build+flash+capture
python3 scripts/compare.py
```

`pio project config --json-output` lists all envs.

## Conventions

- One env per (board, software stack). Native vendor SDK is the baseline;
  the Arduino env of the same board is the A/B comparison.
- Shared benchmarks are pure C in `lib/bench/`. They must only use the
  `hal.h` contract; never include vendor headers there.
- One HAL implementation per stack in `src/hal_*.c[pp]`, fully wrapped in
  `#if defined(BENCH_BACKEND_*)`. Other backends must compile to empty
  translation units (required for ESP-IDF, which has no src filter).
- Entry points: `src/main_native.c` (main/app_main) and
  `src/main_arduino.cpp` (setup/loop), each guarded by
  `BENCH_USE_*_MAIN`.
- Benchmarks must perturb inputs per iteration; no inlinable library calls
  in timed loops. Report via `bench_report()`.
- Keep platform pins in `platformio.ini`/`boards/*.ini`; do not float to
  latest.
- Do not edit `.pio/`, generated `sdkconfig.*`, or `results/raw/`.

## Size-constrained targets

CH32V003 (16 KiB flash / 2 KiB RAM) uses `BENCH_SMALL_FLASH=1`,
`BENCH_SMALL_RAM=1`, reduced buffer/matrix sizes and `-Os`. Do not add
libm-heavy benchmarks there without checking the flash budget.
