#include "bench.h"

#ifndef BENCH_SMALL_FLASH
#define BENCH_SMALL_FLASH 0
#endif

#if !BENCH_SMALL_FLASH

/* Real-world control math: a PID loop and a FOC/SVPWM motor update.
 * Hardware-independent, so results compare across MCUs. */

#define PID_WORK 12u
#define FOC_WORK 24u

static volatile float g_sink_f;

typedef struct {
    float kp, ki, kd;
    float setpoint, meas, integ, prev_err;
} pid_ctx;

static void pid_body(void *p, uint32_t iters)
{
    pid_ctx *c = (pid_ctx *)p;
    float err;
    float out;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        err = c->setpoint - c->meas;               /* sub          */
        c->integ += err * 0.001f;                  /* mul, add     */
        out = c->kp * err                          /* mul          */
            + c->ki * c->integ                     /* mul, add     */
            + c->kd * (err - c->prev_err);         /* sub, mul, add*/
        c->prev_err = err;
        c->meas += out * 0.01f - c->meas * 0.001f; /* 2 mul, sub, add */
        if (c->meas > 100.0f) {                    /* clamp        */
            c->meas = 100.0f;
        }
    }
    g_sink_f = c->meas;
}

typedef struct {
    float a, b, c;
    float cs, sn;
} foc_ctx;

static void foc_body(void *p, uint32_t iters)
{
    foc_ctx *c = (foc_ctx *)p;
    uint32_t i;

    for (i = 0; i < iters; i++) {
        float alpha = c->a;                        /* Clarke       */
        float beta = (c->a + 2.0f * c->b) * 0.57735027f;

        float d = alpha * c->cs + beta * c->sn;    /* Park         */
        float q = -alpha * c->sn + beta * c->cs;

        float vd = d * 0.9f - q * 0.1f;            /* current loop */
        float vq = q * 0.9f + d * 0.1f;

        float va = vd * c->cs - vq * c->sn;        /* inverse Park */
        float vb = vd * c->sn + vq * c->cs;

        float dmax = va > vb ? va : vb;
        float dmin = va < vb ? va : vb;
        float vc = -0.5f * (va + vb);
        if (vc > dmax) {
            dmax = vc;
        }
        if (vc < dmin) {
            dmin = vc;
        }
        float offset = 0.5f - 0.5f * (dmax + dmin);/* SVPWM centering */

        c->a = va + offset;
        c->b = vb + offset;
        c->c = vc + offset;
        c->cs += 0.0001f;
        c->sn += 0.0001f;
    }
    g_sink_f = c->a + c->b + c->c;
}

void bench_pid(void)
{
    pid_ctx c = { 1.2f, 0.05f, 0.01f, 50.0f, 0.0f, 0.0f, 0.0f };
    double v = bench_ops_per_us(pid_body, &c, PID_WORK);
    bench_report("pid", "throughput", v, "Mops/s");
}

void bench_foc(void)
{
    foc_ctx c = { 0.2f, -0.1f, 0.05f, 1.0f, 0.0f };
    double v = bench_ops_per_us(foc_body, &c, FOC_WORK);
    bench_report("foc", "throughput", v, "Mops/s");
}

#endif /* !BENCH_SMALL_FLASH */
