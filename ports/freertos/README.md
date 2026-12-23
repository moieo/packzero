# FreeRTOS port

Runs packzero inside a FreeRTOS scheduler using the upstream POSIX simulator
port (one OS pthread per FreeRTOS task). The port demonstrates that the library
needs no heap, no locks and no blocking calls, so a
`packzero_writer`/`packzero_reader` is a value type that works unchanged in a
task or ISR.

## Build & run

```sh
FREERTOS_KERNEL=/path/to/FreeRTOS-Kernel ./build.sh
/tmp/packzero_freertos/packzero_freertos_bench
```

`build.sh` compiles `FreeRTOS-Kernel` (tasks/queue/list/timers/event_groups/
stream_buffer), the POSIX port (`portable/ThirdParty/GCC/Posix`), `heap_4.c`,
`src/packzero.c` and `main.c`.

## What it measures

- **throughput** — one task round-trips a 4-field telemetry map with no
  yielding: the in-task cost is ~18–19 M ops/s, identical to bare metal,
  because the RTOS adds nothing to the encode/decode path.
- **preemption** — two equal-priority tasks each `taskYIELD()` every iteration,
  forcing a context switch around every operation; all 60,000 round-trips stay
  correct (verified), demonstrating lock-free multi-task safety.
- **stack** — `uxTaskGetStackHighWaterMark` shows the task needs only ~2 KiB of
  FreeRTOS stack (the actual work runs on the pthread stack in this simulator;
  on real hardware the caller's 128-byte buffer is the only requirement).

## Porting to real hardware

Drop `src/packzero.c` and `include/packzero.h` into your BSP; no hooks, no
`config*` changes and no RTOS services are required. The library is freestanding
(`ffreestanding`) and never calls `malloc`, so it needs no heap assignment.
