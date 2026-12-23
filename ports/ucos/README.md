# uC/OS port (uC/OS-II / uC/OS-III)

packzero runs as an ordinary uC/OS task; it uses no uC/OS services, no heap and
no blocking, so it is safe in a task and (for encode into a fixed buffer) in an
ISR.

## Integration

1. Add `src/packzero.c` to your project and `include/` to the include path.
2. Add `ports/ucos/bench_task.c` to build the benchmark task.
3. Call `packzero_bench_start(prio)` from `main()` after `OSInit()` and before
   `OSStart()`.

Expected output (via your BSP `printf`; override `BENCH_PRINTF` if needed):

```
UCOS,iterations=200000,verified=200000,ticks=N,ops_per_sec=M
UCOS,result=PASS
```

`ops_per_sec` is computed from `OS_TICKS_PER_SEC` (tick resolution). For precise
per-op timing use a hardware timer or a higher `OS_TICKS_PER_SEC`.

## uC/OS-III

Replace the task creation with `OSTaskCreate(&tcb, "pzbench", bench_task,
(void *)0, prio, &bench_stk[0], BENCH_STK_SIZE-1, BENCH_STK_SIZE, 0, 0, &err)`
and read the clock with `OSTimeGet(&err)`.

## Porting notes

There is no free-of-charge Linux simulator for uC/OS-II/III, so this port is
provided ready-to-build and is validated on the target/emulator of your choice.
The library itself is freestanding and deterministic: the task stack only needs
to hold your own buffer (128 B in this demo) plus the ~64 B worst-case library
frame.
