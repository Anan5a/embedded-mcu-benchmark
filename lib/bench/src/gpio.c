#include "bench.h"
#include "hal.h"

typedef struct {
    uint8_t pin;
    uint8_t level;
} gpio_ctx;

static void gpio_api_body(void *p, uint32_t iters)
{
    gpio_ctx *c = (gpio_ctx *)p;
    uint8_t level = c->level;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        hal_gpio_write(c->pin, level);
        level ^= 1u;
    }
    c->level = level;
}

static void gpio_fast_body(void *p, uint32_t iters)
{
    gpio_ctx *c = (gpio_ctx *)p;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        hal_gpio_toggle_fast(c->pin);
    }
}

void bench_gpio(void)
{
    gpio_ctx c = { hal_gpio_default_pin(), 0 };

    hal_gpio_init_output(c.pin);

    double v = bench_ops_per_us(gpio_api_body, &c, 1u);
    bench_report("gpio_api", "calls", v, "Mcalls/s");

    if (hal_gpio_fast_supported()) {
        double f = bench_ops_per_us(gpio_fast_body, &c, 1u);
        bench_report("gpio_fast", "calls", f, "Mcalls/s");
    }
}
