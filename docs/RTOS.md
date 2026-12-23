# RTOS Integration

packzero performs no OS calls, no heap allocation and no blocking operations,
and keeps no global or static state. A `packzero_writer` or `packzero_reader`
is a caller-owned value, so encoding and decoding cost is identical on bare
metal, in a host process and inside any RTOS task; an RTOS adds only scheduling
and tick overhead around the library. This page describes the four RTOS
integrations and the measured cost in a task context and under forced preemption.

## Integrations

| RTOS | Integration | Status | Directory |
|---|---|---|---|
| FreeRTOS | upstream POSIX simulator port | measured | `ports/freertos/` |
| RT-Thread | `SConscript` + native thread | port included | `ports/rt-thread/` |
| Zephyr | module + `native_sim` sample | port included | `ports/zephyr/` |
| uC/OS-II/III | task + tick timing | port included | `ports/ucos/` |

All four ports share one round-trip core (`ports/rtos_roundtrip.h`), so results
are directly comparable across RTOSes and targets.

## FreeRTOS (POSIX simulator)

```text
FREERTOS,phase=throughput,iterations=200000,verified=200000,seconds=0.0106,ops_per_sec=18935164
FREERTOS,phase=throughput,stack_high_water_mark_bytes=2043
FREERTOS,phase=preemption,task=preempt1,iterations=30000,verified=30000,...ops_per_sec=22332
FREERTOS,phase=preemption,task=preempt2,iterations=30000,verified=30000,...ops_per_sec=22332
FREERTOS,shutdown,verified_total=260000
```

| Phase | Result |
|---|---|
| Throughput (1 task, no yield) | 18,935,164 round-trips/s (200,000 iterations, 200,000 verified), equal to bare-metal execution |
| Preemption (2 tasks, `taskYIELD()` on every operation) | 22,332 round-trips/s per task; 60,000/60,000 verified |
| Task stack | high-water mark 2,043 B (simulator task; execution runs on the simulator's pthread stack) |

The difference between throughput and preemption results is the context-switch
cost of the simulator's pthread implementation. The codec performs no blocking
and holds no state across operations.

## Resource footprint

| Property | Value |
|---|---|
| Heap allocations | 0 |
| Blocking calls | 0 |
| Global or static state | 0 |
| Largest static stack frame (Cortex-M0+) | 56 B |
| Writer + reader context (32-bit target) | 16 B + 12 B = 28 B |
| ISR-safe (encode into a fixed buffer) | yes |

## Porting notes

Because the codec makes no RTOS calls, its cycle count on a given CPU is fixed.
Moving the same code to RT-Thread, Zephyr or uC/OS changes only the
context-switch and tick overhead the RTOS adds around each call, and the task
stack the RTOS reserves. The included ports allow the same round-trip benchmark
to be reproduced on a specific toolchain and target.