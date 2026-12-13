#include "bench.h"
#include "hal.h"

#ifndef BENCH_DAC_PIN
#define BENCH_DAC_PIN 25
#endif

static void dac_body(void *p, uint32_t iters)
{
    uint32_t value = 0;
    uint32_t i;

    (void)p;
    for (i = 0; i < iters; i++) {
        value = (value + 1u) & 0xFFu;
        hal_dac_write((uint8_t)value);
    }
}

void bench_dac(void)
{
    if (!hal_dac_init((uint8_t)BENCH_DAC_PIN)) {
        return;
    }
    double v = bench_ops_per_us(dac_body, NULL, 1u);
    bench_report("dac", "rate", v, "Msamples/s");
}
