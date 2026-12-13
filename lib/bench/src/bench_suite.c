#include "bench.h"
#include "hal.h"

#ifndef BENCH_GROUPS
#define BENCH_GROUPS (BENCH_GROUP_COMPUTE | BENCH_GROUP_MEMORY | \
                      BENCH_GROUP_PERIPHERAL)
#endif

void bench_main(void)
{
    bench_hal_init();

    hal_print("\n# mcu-benchmarks v1\n");
    bench_config_str("board", BENCH_BOARD_NAME);
#if defined(BENCH_BACKEND_NAME)
    bench_config_str("backend", BENCH_BACKEND_NAME);
#endif
    bench_config_str("arch", hal_arch_name());
    bench_config_u32("cpu_hz", hal_cpu_hz());
    bench_config_u32("cpu_cores", hal_cpu_cores());
    bench_info();
    bench_config_u32("min_ms", BENCH_MIN_MS);
    bench_config_u32("groups", BENCH_GROUPS);

    if (BENCH_GROUPS & BENCH_GROUP_COMPUTE) {
        bench_int_alu();
        bench_int_div();
        if (hal_cpu_cores() > 1) {
            bench_multicore();
        }
        bench_float_arith();
#if !defined(BENCH_SMALL_FLASH) || !BENCH_SMALL_FLASH
        bench_float_trig();
#endif
        bench_bitops();
#if !defined(BENCH_SMALL_FLASH) || !BENCH_SMALL_FLASH
        bench_pid();
        bench_foc();
#endif
    }
    if (BENCH_GROUPS & BENCH_GROUP_MEMORY) {
        bench_memcpy();
        bench_memset();
        bench_matmul();
        bench_crc32();
    }
    if (BENCH_GROUPS & BENCH_GROUP_PERIPHERAL) {
        bench_gpio();
        bench_adc();
        bench_dac();
        bench_pwm();
    }

    hal_print("BENCH_END\n");
}
