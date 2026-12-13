#include "bench.h"

#ifndef BENCH_MATMUL_N
#define BENCH_MATMUL_N 16
#endif

#define N BENCH_MATMUL_N

static int32_t g_a[N][N];
static int32_t g_b[N][N];
static int32_t g_c[N][N];
static volatile int32_t g_sink;

static void matmul_body(void *p, uint32_t iters)
{
    uint32_t it;
    (void)p;

    for (it = 0; it < iters; it++) {
        int i, j, k;

        /* Perturb one input so the compiler cannot hoist the product. */
        g_a[0][it % N] ^= (int32_t)(it + 1u);

        for (i = 0; i < N; i++) {
            for (j = 0; j < N; j++) {
                int32_t sum = 0;
                for (k = 0; k < N; k++) {
                    sum += g_a[i][k] * g_b[k][j];
                }
                g_c[i][j] = sum;
            }
        }
    }
    g_sink = g_c[0][0] + g_c[N - 1][N - 1];
}

void bench_matmul(void)
{
    int i, j;

    for (i = 0; i < N; i++) {
        for (j = 0; j < N; j++) {
            g_a[i][j] = (int32_t)((i * N + j) & 0xFF);
            g_b[i][j] = (int32_t)((i ^ j) & 0xFF);
        }
    }

    double v = bench_ops_per_us(matmul_body, NULL,
                                (uint32_t)N * N * N);
    bench_report("matmul", "throughput", v, "MMAC/s");
}
