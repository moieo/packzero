/*
 * bench_task.c - packzero benchmark as a uC/OS-II task.
 *
 * Uses OSTimeGet() (tick resolution) for timing; the same round-trip core is
 * shared with the other RTOS ports so results are directly comparable.
 *
 * uC/OS-III port: replace OSTaskCreate with OSTaskCreate(&tcb, ...) and
 * OSTimeGet() with OSTimeGet(&err); the body is unchanged.
 */
#include "includes.h" /* uC/OS-II configuration and services */

#include "packzero.h"
#include "../rtos_roundtrip.h"

#ifndef BENCH_PRINTF
    #include <stdio.h>
    #define BENCH_PRINTF printf
#endif

#define BENCH_ITERS   200000L
#define BENCH_STK_SIZE 512 /* stack entries (see OS_STK on your target) */

static OS_STK bench_stk[BENCH_STK_SIZE];

static void bench_task(void *p_arg)
{
    long i;
    long verified = 0;
    INT32U t0;
    INT32U dt;

    (void)p_arg;
    t0 = OSTimeGet();
    for (i = 0; i < BENCH_ITERS; i++) {
        if (rtos_roundtrip_once() == 0) {
            verified++;
        }
    }
    dt = OSTimeGet() - t0;
    BENCH_PRINTF("UCOS,iterations=%ld,verified=%ld,ticks=%lu,ops_per_sec=%lu\n",
                 BENCH_ITERS, verified, (unsigned long)dt,
                 (unsigned long)((double)verified * OS_TICKS_PER_SEC / (dt ? dt : 1)));
    BENCH_PRINTF("UCOS,result=%s\n", verified == BENCH_ITERS ? "PASS" : "FAIL");
}

void packzero_bench_start(INT8U prio)
{
    OSTaskCreate(bench_task, (void *)0, &bench_stk[BENCH_STK_SIZE - 1], prio);
}
