#include "bench.h"
#include "hal.h"

#define MC_WORK   7u
#define MC_ROUNDS 5
#define MC_MAX    2u

typedef struct {
    uint32_t seed;
    uint32_t iters;
    volatile uint32_t sink;
} mc_ctx;

/* Keep workers on separate cache lines to avoid false sharing. */
static mc_ctx g_mc[MC_MAX] __attribute__((aligned(64)));

static void mc_worker(void *p)
{
    mc_ctx *c = (mc_ctx *)p;
    uint32_t x = c->seed | 1u;
    uint32_t y = 0x9E3779B9u;
    uint32_t acc = x;
    uint32_t i;

    for (i = 0; i < c->iters; i++) {
        x += 0x01234567u;
        y ^= x;
        x = (x << 5) | (x >> 27);
        acc += x * y;
        acc ^= y >> 3;
    }
    c->sink = acc ^ x ^ y;
    c->seed = x;
}

static uint32_t mc_time(uint32_t iters, uint8_t cores)
{
    void *args[MC_MAX];
    uint8_t i;
    uint32_t t0;

    for (i = 0; i < cores; i++) {
        g_mc[i].seed = 0x12345678u + i;
        g_mc[i].iters = iters;
        args[i] = &g_mc[i];
    }

    t0 = hal_micros();
    hal_parallel_run(mc_worker, args, cores);
    return hal_micros() - t0;
}

void bench_multicore(void)
{
    const uint32_t budget_us = (uint32_t)BENCH_MIN_MS * 1000u;
    uint8_t cores = hal_cpu_cores();
    uint32_t iters = 16;
    uint32_t dt = 0;
    uint32_t best1 = 0xFFFFFFFFu;
    uint32_t bestn = 0xFFFFFFFFu;
    unsigned i;

    if (cores > MC_MAX) {
        cores = MC_MAX;
    }
    if (cores < 2u) {
        return;
    }

    for (i = 0; i < 24; i++) {
        dt = mc_time(iters, 1);
        if (dt >= budget_us || iters >= (1UL << 22)) {
            break;
        }
        uint32_t next;
        if (dt == 0) {
            next = iters * 16u;
        } else {
            next = (uint32_t)(((uint64_t)iters * budget_us) / dt);
            if (next <= iters) {
                next = iters * 2u;
            }
        }
        if (next > (1UL << 22)) {
            next = (1UL << 22);
        }
        iters = next;
    }

    for (i = 0; i < MC_ROUNDS; i++) {
        dt = mc_time(iters, 1);
        if (dt == 0) {
            dt = 1;
        }
        if (dt < best1) {
            best1 = dt;
        }

        dt = mc_time(iters, cores);
        if (dt == 0) {
            dt = 1;
        }
        if (dt < bestn) {
            bestn = dt;
        }
    }

    double single = ((double)iters * MC_WORK) / (double)best1;
    double multi = ((double)iters * MC_WORK * cores) / (double)bestn;

    bench_report("int_alu_1c", "throughput", single, "Mops/s");
    bench_report("int_alu_mt", "throughput", multi, "Mops/s");
    bench_report("int_alu_mt", "efficiency",
                 100.0 * multi / (single * cores), "%");
}
