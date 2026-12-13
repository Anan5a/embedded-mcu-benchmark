#include "bench.h"

#include <stdint.h>
#include <stddef.h>

#ifndef BENCH_CRC_BYTES
#define BENCH_CRC_BYTES 256
#endif

#ifndef BENCH_SMALL_RAM
#define BENCH_SMALL_RAM 0
#endif

typedef uint32_t (*crc_fn)(const uint8_t *, size_t);

static uint8_t g_buf[BENCH_CRC_BYTES];
static volatile uint32_t g_sink;
static crc_fn volatile g_crc;

static uint32_t crc32_bitwise(const uint8_t *p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    size_t i;
    int k;

    for (i = 0; i < n; i++) {
        c ^= p[i];
        for (k = 0; k < 8; k++) {
            c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
        }
    }
    return ~c;
}

static void crc_body(void *p, uint32_t iters)
{
    uint32_t i;

    (void)p;
    for (i = 0; i < iters; i++) {
        g_buf[i % BENCH_CRC_BYTES] ^= (uint8_t)i;
        g_sink = g_crc(g_buf, BENCH_CRC_BYTES);
    }
}

#if !BENCH_SMALL_RAM
static uint32_t g_table[256];

static uint32_t crc32_table(const uint8_t *p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    size_t i;

    for (i = 0; i < n; i++) {
        c = g_table[(c ^ p[i]) & 0xFFu] ^ (c >> 8);
    }
    return ~c;
}

static void crc_table_init(void)
{
    uint32_t i;
    int k;

    for (i = 0; i < 256; i++) {
        uint32_t v = i;
        for (k = 0; k < 8; k++) {
            v = (v & 1u) ? (0xEDB88320u ^ (v >> 1)) : (v >> 1);
        }
        g_table[i] = v;
    }
}
#endif

void bench_crc32(void)
{
    uint32_t i;

    for (i = 0; i < BENCH_CRC_BYTES; i++) {
        g_buf[i] = (uint8_t)(i * 13u + 5u);
    }

    g_crc = crc32_bitwise;
    double v = bench_ops_per_us(crc_body, NULL, BENCH_CRC_BYTES);
    bench_report("crc32_bitwise", "bandwidth", v, "MB/s");

#if !BENCH_SMALL_RAM
    crc_table_init();
    g_crc = crc32_table;
    v = bench_ops_per_us(crc_body, NULL, BENCH_CRC_BYTES);
    bench_report("crc32_table", "bandwidth", v, "MB/s");
#endif
}
