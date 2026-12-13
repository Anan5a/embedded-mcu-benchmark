#include "bench.h"
#include "hal.h"

#define BENCH_ROUNDS    5
#define BENCH_MAX_ITERS (1UL << 22)

static uint32_t time_run(bench_fn fn, void *ctx, uint32_t iters)
{
    uint32_t t0 = hal_micros();
    fn(ctx, iters);
    return hal_micros() - t0;
}

double bench_ops_per_us(bench_fn fn, void *ctx, uint32_t work_per_iter)
{
    const uint32_t budget_us = (uint32_t)BENCH_MIN_MS * 1000u;
    uint32_t iters = 16;
    uint32_t dt = 0;
    uint32_t best = 0xFFFFFFFFu;
    unsigned i;

    /* Grow the iteration count until one round covers the budget. */
    for (i = 0; i < 24; i++) {
        dt = time_run(fn, ctx, iters);
        if (dt >= budget_us || iters >= BENCH_MAX_ITERS) {
            break;
        }
        uint32_t next;
        if (dt == 0) {
            /* Timer resolution coarser than this run: grow aggressively. */
            next = iters * 16u;
        } else {
            next = (uint32_t)(((uint64_t)iters * budget_us) / dt);
            if (next <= iters) {
                next = iters * 2u;
            }
        }
        if (next > BENCH_MAX_ITERS) {
            next = BENCH_MAX_ITERS;
        }
        iters = next;
    }

    for (i = 0; i < BENCH_ROUNDS; i++) {
        dt = time_run(fn, ctx, iters);
        if (dt == 0) {
            dt = 1;
        }
        if (dt < best) {
            best = dt;
        }
    }

    return ((double)iters * (double)work_per_iter) / (double)best;
}

/* Minimal formatting keeps newlib's printf out of small-flash targets. */
static char *put_str(char *p, const char *s)
{
    while (*s != '\0') {
        *p++ = *s++;
    }
    return p;
}

static char *put_u32(char *p, uint32_t v)
{
    char tmp[10];
    unsigned n = 0;

    do {
        tmp[n++] = (char)('0' + (v % 10u));
        v /= 10u;
    } while (v != 0u);
    while (n != 0u) {
        *p++ = tmp[--n];
    }
    return p;
}

static void emit(char *buf, char *end)
{
    *end = '\0';
    hal_print(buf);
}

static uint32_t scaled_thousandths(double value)
{
    if (value < 0.0) {
        value = 0.0;
    }
    return (uint32_t)(value * 1000.0 + 0.5);
}

void bench_config_str(const char *key, const char *value)
{
    char buf[96];
    char *p = buf;

    p = put_str(p, "CFG,");
    p = put_str(p, key);
    p = put_str(p, ",");
    p = put_str(p, value);
    p = put_str(p, "\n");
    emit(buf, p);
}

void bench_config_u32(const char *key, uint32_t value)
{
    char buf[48];
    char *p = buf;

    p = put_str(p, "CFG,");
    p = put_str(p, key);
    p = put_str(p, ",");
    p = put_u32(p, value);
    p = put_str(p, "\n");
    emit(buf, p);
}

void bench_report(const char *bench, const char *metric, double value,
                  const char *unit)
{
    char buf[112];
    char *p = buf;
    uint32_t scaled = scaled_thousandths(value);

    p = put_str(p, "RESULT,");
    p = put_str(p, bench);
    p = put_str(p, ",");
    p = put_str(p, metric);
    p = put_str(p, ",");
    p = put_u32(p, scaled / 1000u);
    p = put_str(p, ".");
    uint32_t frac = scaled % 1000u;
    if (frac < 100u) {
        *p++ = '0';
    }
    if (frac < 10u) {
        *p++ = '0';
    }
    p = put_u32(p, frac);
    p = put_str(p, ",");
    p = put_str(p, unit);
    p = put_str(p, "\n");
    emit(buf, p);
}
