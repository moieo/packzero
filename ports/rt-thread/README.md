# RT-Thread port

Runs the same round-trip benchmark as a native RT-Thread thread.

## Integration

1. Copy the packzero tree into your RT-Thread workspace (or a package).
2. Add `ports/rt-thread/` to your `SConscript` include, or merge the included
   `SConscript` into your BSP. It builds `src/packzero.c` with
   `-I ../../include`.
3. Enable the dependency `PKG_USING_PACKZERO`.

`bench_thread.c` defines `packzero_bench_start()` and auto-runs it via
`INIT_APP_EXPORT`; it prints:

```
RTTHREAD,iterations=200000,verified=200000,ticks=N,ops_per_sec=M
RTTHREAD,result=PASS
```

`ops_per_sec` is computed from `RT_TICK_PER_SECOND` (a 1 ms tick gives ms
resolution; for precise numbers use a hardware timer on your target).

## Porting notes

packzero is freestanding and RTOS-agnostic: no RT-Thread API calls, no heap, no
blocking, constant stack (~64 B worst frame). The thread stack only needs to
cover your own buffer (128 B in this demo); the 4 KiB here is generous.
