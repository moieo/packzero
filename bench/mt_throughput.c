/**
 * @file mt_throughput.c
 * @brief High-concurrency throughput benchmark for packzero (pthreads).
 *
 * Spawns N threads; each thread owns its private writer, reader and buffer and
 * round-trips a representative telemetry map in a tight loop.  packzero keeps
 * no globals and never allocates, so threads share no state, need no locks and
 * scale with the core count until memory bandwidth saturates.
 *
 * Build:  cc -O2 -pthread -Iinclude mt_throughput.c src/packzero.c -o mt_throughput
 * Run:    ./mt_throughput [threads] [iterations_per_thread]
 */
#define _POSIX_C_SOURCE 199309L

#include "packzero.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MAX_THREADS 256

typedef struct worker_arg {
    int id;
    long long iters;
    double seconds;
    int bad; /* nonzero on any verification mismatch */
} worker_arg;

static double now_seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static void *worker(void *p)
{
    worker_arg *a = (worker_arg *)p;
    unsigned char buf[128];
    unsigned char payload[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    long long i;
    double t0;
    int bad = 0;

    t0 = now_seconds();
    for (i = 0; i < a->iters; i++) {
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
        if (packzero_writer_error(&w) != PACKZERO_OK) { bad = 1; break; }

        packzero_reader_init(&r, buf, packzero_writer_size(&w));
        if (packzero_read_map_header(&r, &pairs) != PACKZERO_OK || pairs != 4) { bad = 1; break; }
        if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 2 || (k[0] != 'i' || k[1] != 'd')) { bad = 1; break; }
        if (packzero_read_uint(&r, &id) != PACKZERO_OK || id != 1001u) { bad = 1; break; }
        if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 6 || (k[0] != 'o' || k[1] != 'n')) { bad = 1; break; }
        if (packzero_read_bool(&r, &online) != PACKZERO_OK || online != 1) { bad = 1; break; }
        if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 4 || (k[0] != 't' || k[1] != 'e')) { bad = 1; break; }
        if (packzero_read_int(&r, &temp) != PACKZERO_OK || temp != -1250) { bad = 1; break; }
        if (packzero_read_str(&r, &k, &klen) != PACKZERO_OK || klen != 7 || (k[0] != 'p' || k[1] != 'a')) { bad = 1; break; }
        if (packzero_read_bin(&r, &body, &blen) != PACKZERO_OK || blen != 8) { bad = 1; break; }
    }
    a->seconds = now_seconds() - t0;
    a->bad = bad;
    return NULL;
}

int main(int argc, char **argv)
{
    int threads = (argc > 1) ? atoi(argv[1]) : 0;
    long long iters = (argc > 2) ? atoll(argv[2]) : 200000;
    pthread_t th[MAX_THREADS];
    worker_arg args[MAX_THREADS];
    double wall0, wall;
    long long total_ops = 0;
    double min_t = 0, max_t = 0, sum_t = 0;
    int i;

    if (threads <= 0) {
        threads = 8;
    }
    if (threads > MAX_THREADS) {
        threads = MAX_THREADS;
    }
    if (iters <= 0) {
        iters = 200000;
    }

    wall0 = now_seconds();
    for (i = 0; i < threads; i++) {
        args[i].id = i;
        args[i].iters = iters;
        args[i].seconds = 0.0;
        args[i].bad = 0;
        if (pthread_create(&th[i], NULL, worker, &args[i]) != 0) {
            fprintf(stderr, "pthread_create failed at %d\n", i);
            return 2;
        }
    }
    for (i = 0; i < threads; i++) {
        pthread_join(th[i], NULL);
    }
    wall = now_seconds() - wall0;

    for (i = 0; i < threads; i++) {
        total_ops += args[i].iters;
        sum_t += args[i].seconds;
        if (i == 0 || args[i].seconds < min_t) min_t = args[i].seconds;
        if (i == 0 || args[i].seconds > max_t) max_t = args[i].seconds;
        if (args[i].bad) {
            printf("MT_THROUGHPUT,threads=%d,iterations=%lld,result=FAIL,thread=%d\n",
                   threads, iters, i);
            return 1;
        }
    }

    printf("MT_THROUGHPUT,threads=%d,iterations_per_thread=%lld,total_ops=%lld\n",
           threads, iters, total_ops);
    printf("MT_THROUGHPUT,threads=%d,wall_seconds=%.3f,aggregate_ops_per_sec=%.0f\n",
           threads, wall, (double)total_ops / wall);
    printf("MT_THROUGHPUT,threads=%d,per_thread_ops_per_sec_min=%.0f,max=%.0f,mean=%.0f\n",
           threads, (double)iters / max_t, (double)iters / min_t,
           (double)total_ops / sum_t);
    printf("MT_THROUGHPUT,threads=%d,result=PASS\n", threads);
    return 0;
}
