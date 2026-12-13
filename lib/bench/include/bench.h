#ifndef MCU_BENCH_BENCH_H
#define MCU_BENCH_BENCH_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Suite groups, selected by BENCH_GROUPS (default: all). */
#define BENCH_GROUP_COMPUTE    0x01u
#define BENCH_GROUP_MEMORY     0x02u
#define BENCH_GROUP_PERIPHERAL 0x04u

/* Each measurement round runs for at least this long (ms). */
#ifndef BENCH_MIN_MS
#define BENCH_MIN_MS 250
#endif

#ifndef BENCH_BOARD_NAME
#define BENCH_BOARD_NAME "unknown"
#endif

/* Benchmark body: processes `iters` iterations of one work unit. */
typedef void (*bench_fn)(void *ctx, uint32_t iters);

/*
 * Run fn long enough to collect a stable sample (>= BENCH_MIN_MS per round,
 * best of 5 rounds). Returns work units per microsecond: numerically
 * Mops/s for instruction-like work, MB/s for byte counts, MMAC/s for MACs.
 */
double bench_ops_per_us(bench_fn fn, void *ctx, uint32_t work_per_iter);

/* Output helpers. Line formats are parsed by scripts/run_bench.py. */
void bench_config_str(const char *key, const char *value);
void bench_config_u32(const char *key, uint32_t value);
void bench_report(const char *bench, const char *metric, double value,
                  const char *unit);

/* Entry point shared by all backends. */
void bench_main(void);

void bench_int_alu(void);
void bench_int_div(void);
void bench_multicore(void);
void bench_float_arith(void);
void bench_float_trig(void);
void bench_bitops(void);
void bench_memcpy(void);
void bench_memset(void);
void bench_matmul(void);
void bench_crc32(void);
void bench_gpio(void);
void bench_adc(void);
void bench_dac(void);
void bench_pwm(void);
void bench_pid(void);
void bench_foc(void);
void bench_info(void);

#ifdef __cplusplus
}
#endif

#endif /* MCU_BENCH_BENCH_H */
