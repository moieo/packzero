/*
 * main.c - packzero benchmark running inside FreeRTOS (POSIX simulator port).
 *
 * Demonstrates that packzero needs no heap, no locks and no blocking calls, so
 * it runs identically inside a FreeRTOS task as it does on bare metal / a host
 * process.  Two phases are run:
 *   1. throughput   - one task round-trips a telemetry map with no yielding;
 *   2. preemption   - two equal-priority tasks each yield every iteration, so
 *                     every operation is interleaved with a context switch.
 *
 * Build: see ports/freertos/build.sh (needs a FreeRTOS-Kernel checkout).
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <unistd.h>
#include <time.h>

#include "FreeRTOS.h"
#include "task.h"

#include "packzero.h"

#define PHASE1_ITERS 200000L
#define PHASE2_ITERS 30000L
#define BENCH_STACK  (configMINIMAL_STACK_SIZE * 2)

static volatile long g_verified = 0; /* number of successfully verified round-trips */
static volatile int g_preempt_done = 0;

static void preempt_task(void *arg);
static void preempt_supervisor(void *arg);

static double now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

/* Encode + decode + verify one telemetry map.  Returns 0 on success. */
static int round_trip_once(void)
{
    unsigned char buf[128];
    unsigned char payload[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    packzero_writer w;
    packzero_reader r;
    packzero_size_t pairs;
    const packzero_u8 *k;
    packzero_size_t klen;
    const packzero_u8 *body;
    packzero_size_t blen;
    packzero_u32 id = 0;
    int online = 0;
    packzero_i32 temp = 0;

    packzero_writer_init(&w, buf, (packzero_size_t)sizeof(buf));
    packzero_write_map_header(&w, 4);
    packzero_write_cstr(&w, "id");
    packzero_write_uint(&w, 1001u);
    packzero_write_cstr(&w, "online");
    packzero_write_bool(&w, 1);
    packzero_write_cstr(&w, "temp");
    packzero_write_int(&w, -1250);
    packzero_write_cstr(&w, "payload");
    packzero_write_bin(&w, payload, (packzero_size_t)sizeof(payload));
    if (packzero_writer_error(&w) != PACKZERO_OK) return 1;

    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    if (packzero_read_map_header(&r, &pairs) != PACKZERO_OK || pairs != 4) return 1;
    if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 2 || k[0] != 'i' || k[1] != 'd') return 1;
    if (packzero_read_uint(&r, &id) != PACKZERO_OK || id != 1001u) return 1;
    if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 6 || k[0] != 'o' || k[1] != 'n') return 1;
    if (packzero_read_bool(&r, &online) != PACKZERO_OK || online != 1) return 1;
    if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 4 || k[0] != 't' || k[1] != 'e') return 1;
    if (packzero_read_int(&r, &temp) != PACKZERO_OK || temp != -1250) return 1;
    if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 7 || k[0] != 'p' || k[1] != 'a') return 1;
    if (packzero_read_bin(&r, &body, &blen) != PACKZERO_OK || blen != 8) return 1;
    return 0;
}

static void throughput_task(void *arg)
{
    long i;
    long verified = 0;
    double t0 = now_seconds();

    (void)arg;
    printf("FREERTOS,phase=throughput,start,iterations=%ld\n", PHASE1_ITERS);
    for (i = 0; i < PHASE1_ITERS; i++) {
        if (round_trip_once() == 0) verified++;
    }
    printf("FREERTOS,phase=throughput,iterations=%ld,verified=%ld,seconds=%.4f,ops_per_sec=%.0f\n",
           PHASE1_ITERS, verified, now_seconds() - t0, (double)verified / (now_seconds() - t0));
    printf("FREERTOS,phase=throughput,stack_high_water_mark_bytes=%u\n",
           (unsigned)uxTaskGetStackHighWaterMark(NULL));
    g_verified += verified;

    /* Start phase 2: two tasks that yield every iteration. */
    xTaskCreate(preempt_task, "preempt1", BENCH_STACK, NULL, 1, NULL);
    xTaskCreate(preempt_task, "preempt2", BENCH_STACK, NULL, 1, NULL);
    if (xTaskCreate(preempt_supervisor, "super", BENCH_STACK, NULL, 1, NULL) != pdPASS) {
        printf("FREERTOS,phase=preemption,supervisor=CREATE_FAIL\n");
        vTaskEndScheduler();
    }
    vTaskDelete(NULL);
}

static void preempt_task(void *arg)
{
    long i;
    long verified = 0;
    double t0 = now_seconds();

    (void)arg;
    for (i = 0; i < PHASE2_ITERS; i++) {
        if (round_trip_once() == 0) verified++;
        taskYIELD(); /* force a context switch between the two tasks every op */
    }
    printf("FREERTOS,phase=preemption,task=%s,iterations=%ld,verified=%ld,seconds=%.4f,ops_per_sec=%.0f\n",
           pcTaskGetName(NULL), PHASE2_ITERS, verified, now_seconds() - t0,
           (double)verified / (now_seconds() - t0));
    g_verified += verified;
    g_preempt_done++;
    vTaskDelete(NULL);
}

static void preempt_supervisor(void *arg)
{
    (void)arg;
    printf("FREERTOS,phase=preemption,supervisor=start,preempt_done=%d\n", g_preempt_done);
    while (g_preempt_done < 2) {
        vTaskDelay(1);
    }
    printf("FREERTOS,phase=preemption,supervisor=done\n");
    vTaskEndScheduler();
}

int main(void)
{
    BaseType_t created;
    setvbuf(stdout, NULL, _IONBF, 0);
    created = xTaskCreate(throughput_task, "throughput", BENCH_STACK, NULL, 1, NULL);
    printf("FREERTOS,startup,task_create=%s\n", created == pdPASS ? "PASS" : "FAIL");
    vTaskStartScheduler();
    printf("FREERTOS,shutdown,verified_total=%ld\n", g_verified);
    return 0;
}

void vApplicationIdleHook(void)
{
    usleep(15000); /* yield the host CPU while idle */
}
