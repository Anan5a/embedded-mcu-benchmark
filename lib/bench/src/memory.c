#include "bench.h"

#include <string.h>

#ifndef BENCH_MEM_BYTES
#define BENCH_MEM_BYTES 1024
#endif

/* Sizes must be powers of two. */
#define MEM_MASK (BENCH_MEM_BYTES - 1)

typedef void *(*copy_fn)(void *, const void *, size_t);
typedef void *(*fill_fn)(void *, int, size_t);

static uint8_t g_src[BENCH_MEM_BYTES];
static uint8_t g_dst[BENCH_MEM_BYTES];
static volatile uint32_t g_sink;

/* Volatile function pointers keep the compiler from inlining or hoisting
 * repeated library calls. */
static copy_fn volatile g_copy = memcpy;
static fill_fn volatile g_fill = memset;

typedef struct {
    uint8_t *src;
    uint8_t *dst;
} mem_ctx;

static void memcpy_body(void *p, uint32_t iters)
{
    mem_ctx *c = (mem_ctx *)p;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        g_copy(c->dst, c->src, BENCH_MEM_BYTES);
        /* Keep every iteration's result observable without distorting it. */
        c->src[i & MEM_MASK] ^= (uint8_t)i;
    }
    g_sink = (uint32_t)c->dst[0] ^ c->src[0];
}

static void memset_body(void *p, uint32_t iters)
{
    mem_ctx *c = (mem_ctx *)p;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        g_fill(c->dst, (int)(i & 0xFFu), BENCH_MEM_BYTES);
        c->dst[i & MEM_MASK] ^= 1u;
    }
    g_sink = (uint32_t)c->dst[0] ^ c->dst[MEM_MASK];
}

void bench_memcpy(void)
{
    mem_ctx c = { g_src, g_dst };
    uint32_t i;

    for (i = 0; i < BENCH_MEM_BYTES; i++) {
        g_src[i] = (uint8_t)(i * 7u + 1u);
        g_dst[i] = 0;
    }
    double v = bench_ops_per_us(memcpy_body, &c, BENCH_MEM_BYTES);
    bench_report("memcpy", "bandwidth", v, "MB/s");
}

void bench_memset(void)
{
    mem_ctx c = { g_src, g_dst };
    uint32_t i;

    for (i = 0; i < BENCH_MEM_BYTES; i++) {
        g_dst[i] = (uint8_t)i;
    }
    double v = bench_ops_per_us(memset_body, &c, BENCH_MEM_BYTES);
    bench_report("memset", "bandwidth", v, "MB/s");
}
