#ifndef PZ_MSVC_TIME_SHIM_H
#define PZ_MSVC_TIME_SHIM_H

/* MSVC compatibility shim for bench_compare.c: provides a monotonic nanosecond
   clock through QueryPerformanceCounter and keeps the GNU ld --wrap helpers
   linkable when no linker wrapping is available. Allocation counters stay 0
   under MSVC; use the MinGW build for alloc_calls_per_100 measurements. */

#include <time.h>
#include <stdlib.h>
#include <windows.h>

static int pz_clock_gettime_monotonic(struct timespec *ts)
{
    LARGE_INTEGER freq;
    LARGE_INTEGER cnt;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&cnt);
    ts->tv_sec = (time_t)(cnt.QuadPart / freq.QuadPart);
    ts->tv_nsec = (long)(((cnt.QuadPart % freq.QuadPart) * 1000000000LL) / freq.QuadPart);
    return 0;
}

#define clock_gettime(cid, ts) (pz_clock_gettime_monotonic(ts), (void)(cid))
#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 1
#endif
#define __real_malloc malloc
#define __real_calloc calloc
#define __real_realloc realloc
#define __real_free free

#endif