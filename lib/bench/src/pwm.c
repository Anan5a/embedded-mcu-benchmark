#include "bench.h"
#include "hal.h"

#ifndef BENCH_PWM_PIN
#define BENCH_PWM_PIN 4
#endif

static void pwm_body(void *p, uint32_t iters)
{
    uint32_t duty = 0;
    uint32_t i;

    (void)p;
    for (i = 0; i < iters; i++) {
        duty = (duty + 1u) & 0xFFu;
        hal_pwm_write(duty);
    }
}

void bench_pwm(void)
{
    if (!hal_pwm_init((uint8_t)BENCH_PWM_PIN, 1000u, 8u)) {
        return;
    }

    double v = bench_ops_per_us(pwm_body, NULL, 1u);
    bench_report("pwm_update", "calls", v, "Mcalls/s");

    uint32_t freq = hal_pwm_max_freq((uint8_t)BENCH_PWM_PIN, 8u);
    if (freq != 0u) {
        bench_report("pwm_max_freq", "rate", (double)freq / 1000.0,
                     "kHz");
    }
}
