/*
 * main.c - packzero benchmark as a Zephyr application.
 *
 * Uses k_uptime_get_32() (millisecond resolution) for timing.  The same
 * round-trip core is shared with the other RTOS ports so results are directly
 * comparable.
 */
#include <zephyr/kernel.h>
#include <stdio.h>

#include "packzero.h"
#include "rtos_roundtrip.h"

#define BENCH_ITERS 200000L

int main(void)
{
    long i;
    long verified = 0;
    uint32_t t0;
    uint32_t dt;

    printk("ZEPHYR,start,iterations=%ld\n", BENCH_ITERS);
    t0 = k_uptime_get_32();
    for (i = 0; i < BENCH_ITERS; i++) {
        if (rtos_roundtrip_once() == 0) {
            verified++;
        }
    }
    dt = k_uptime_get_32() - t0;
    printk("ZEPHYR,iterations=%ld,verified=%ld,milliseconds=%u,ops_per_sec=%u\n",
           BENCH_ITERS, verified, (unsigned)dt,
           (unsigned)((double)verified * 1000.0 / (dt ? dt : 1)));
    printk("ZEPHYR,result=%s\n", verified == BENCH_ITERS ? "PASS" : "FAIL");
    return 0;
}
