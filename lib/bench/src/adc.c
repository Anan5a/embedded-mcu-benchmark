#include "bench.h"
#include "hal.h"

#ifndef BENCH_ADC_PIN
#define BENCH_ADC_PIN 4
#endif

static volatile uint32_t g_sink;

static void adc_body(void *p, uint32_t iters)
{
    uint32_t acc = 0;
    uint32_t i;

    (void)p;
    for (i = 0; i < iters; i++) {
        acc += hal_adc_read();
    }
    g_sink = acc;
}

void bench_adc(void)
{
    if (!hal_adc_init((uint8_t)BENCH_ADC_PIN)) {
        return;
    }
    double v = bench_ops_per_us(adc_body, NULL, 1u);
    bench_report("adc", "rate", v, "Msamples/s");
}
