/*
 * bench_thread.c - packzero benchmark as an RT-Thread thread.
 *
 * Uses rt_tick_get() for timing; the same round-trip core is shared with the
 * other RTOS ports so results are directly comparable.  Auto-starts via
 * INIT_APP_EXPORT once the scheduler is up.
 */
#include <rtthread.h>

#include "packzero.h"
#include "../rtos_roundtrip.h"

#define BENCH_ITERS 200000L

static void packzero_bench_thread_entry(void *parameter)
{
    long i;
    long verified = 0;
    rt_tick_t t0;
    rt_tick_t dt;

    (void)parameter;
    t0 = rt_tick_get();
    for (i = 0; i < BENCH_ITERS; i++) {
        if (rtos_roundtrip_once() == 0) {
            verified++;
        }
    }
    dt = rt_tick_get() - t0;
    rt_kprintf("RTTHREAD,iterations=%ld,verified=%ld,ticks=%u,ops_per_sec=%u\n",
               BENCH_ITERS, verified, (unsigned)dt,
               (unsigned)((double)verified * RT_TICK_PER_SECOND / (dt ? dt : 1)));
    rt_kprintf("RTTHREAD,result=%s\n", verified == BENCH_ITERS ? "PASS" : "FAIL");
}

int packzero_bench_start(void)
{
    rt_thread_t t = rt_thread_create("pzbench", packzero_bench_thread_entry, RT_NULL,
                                     4096, 25, 10);
    if (t == RT_NULL) {
        return -1;
    }
    rt_thread_startup(t);
    return 0;
}
INIT_APP_EXPORT(packzero_bench_start);
