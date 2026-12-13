#include "bench.h"

#include <math.h>

#ifndef BENCH_SMALL_FLASH
#define BENCH_SMALL_FLASH 0
#endif

static volatile uint32_t g_sink;
static volatile float g_sink_f;

typedef struct {
    uint32_t seed;
} int_ctx;

typedef struct {
    float seed;
} float_ctx;

static void int_alu_body(void *p, uint32_t iters)
{
    int_ctx *c = (int_ctx *)p;
    uint32_t x = c->seed | 1u;
    uint32_t y = 0x9E3779B9u;
    uint32_t acc = x;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        x += 0x01234567u;          /* add      */
        y ^= x;                    /* xor      */
        x = (x << 5) | (x >> 27);  /* rotate   */
        acc += x * y;              /* mul+add  */
        acc ^= y >> 3;             /* shift+xor*/
    }
    g_sink = acc ^ x ^ y;
    c->seed = x;
}

static void int_div_body(void *p, uint32_t iters)
{
    int_ctx *c = (int_ctx *)p;
    uint32_t x = c->seed | 1u;
    uint32_t acc = 0;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        x = x * 1664525u + 1013904223u;         /* mul+add  */
        acc += x / (((x >> 16) & 0xFFu) | 1u);  /* divide   */
        acc ^= x % (((x >> 8) & 0x7u) | 1u);    /* modulo   */
    }
    g_sink = acc;
    c->seed = x;
}

static void float_arith_body(void *p, uint32_t iters)
{
    float_ctx *c = (float_ctx *)p;
    float a = c->seed;
    float b = 1.0000001f;
    float acc = 0.5f;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        acc = acc + a * b;                  /* mul, add       */
        b = b * 1.000001f;                  /* mul            */
        acc = acc / 1.0000001f;             /* div            */
#if BENCH_SMALL_FLASH
        acc = fabsf(acc) + 1.0f;            /* fabs, add      */
#else
        acc = sqrtf(fabsf(acc) + 1.0f);     /* fabs, add, sqrt*/
#endif
        a = a * 0.999999f;                  /* mul            */
    }
    g_sink_f = acc + b;
    c->seed = a;
}

#if !BENCH_SMALL_FLASH
static void float_trig_body(void *p, uint32_t iters)
{
    float_ctx *c = (float_ctx *)p;
    float a = c->seed;
    float t = 0.0f;
    float acc = 0.0f;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        t += 0.001f;
        acc += sinf(a + t) + cosf(a - t);   /* sin, cos */
    }
    g_sink_f = acc;
    c->seed = a + t;
}
#endif

static void bitops_body(void *p, uint32_t iters)
{
    int_ctx *c = (int_ctx *)p;
    uint32_t x = c->seed | 1u;
    uint32_t acc = 0;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        x = x * 1664525u + 1013904223u;      /* mul+add      */
        acc += (uint32_t)__builtin_popcount(x);
        acc ^= (uint32_t)__builtin_clz(x | 1u);
    }
    g_sink = acc;
    c->seed = x;
}

void bench_int_alu(void)
{
    int_ctx c = { 0x12345678u };
    double v = bench_ops_per_us(int_alu_body, &c, 7u);
    bench_report("int_alu", "throughput", v, "Mops/s");
}

void bench_int_div(void)
{
    int_ctx c = { 0x0BADF00Du };
    double v = bench_ops_per_us(int_div_body, &c, 4u);
    bench_report("int_div", "throughput", v, "Mops/s");
}

void bench_float_arith(void)
{
    float_ctx c = { 1.25f };
#if BENCH_SMALL_FLASH
    double v = bench_ops_per_us(float_arith_body, &c, 7u);
#else
    double v = bench_ops_per_us(float_arith_body, &c, 8u);
#endif
    bench_report("float_arith", "throughput", v, "Mops/s");
}

#if !BENCH_SMALL_FLASH
void bench_float_trig(void)
{
    float_ctx c = { 0.25f };
    double v = bench_ops_per_us(float_trig_body, &c, 2u);
    bench_report("float_trig", "throughput", v, "Mops/s");
}
#endif

void bench_bitops(void)
{
    int_ctx c = { 0xC0FFEE00u };
    double v = bench_ops_per_us(bitops_body, &c, 4u);
    bench_report("bitops", "throughput", v, "Mops/s");
}
