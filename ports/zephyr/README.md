# Zephyr port

packzero integrates with Zephyr two ways:

- **Module** — register `ports/zephyr/` in your west workspace (`west.yml`
  `remotes`/`projects`, or `ZEPHYR_EXTRA_MODULES=ports/zephyr`). The module's
  `CMakeLists.txt` builds `src/packzero.c` when `CONFIG_PACKZERO=y`.
- **Sample (self-contained)** — `samples/packzero/` compiles `src/packzero.c`
  directly, so it builds without module registration.

## Build & run (sample)

```sh
west build -b native_sim ports/zephyr/samples/packzero -p always
west build -b native_sim -t run ports/zephyr/samples/packzero
```

Expected output:

```
ZEPHYR,iterations=200000,verified=200000,milliseconds=N,ops_per_sec=M
ZEPHYR,result=PASS
```

`k_uptime_get_32()` is 1 ms resolution; for precise per-op timing on your target
use a hardware timer (`k_cycle_get_32()` / `sys_clock_hw_cycles_per_sec()`).

## Porting notes

packzero uses no Zephyr API, no heap and no blocking, and has a largest static
stack frame of 56 B on Cortex-M0+, so it is safe in both thread and ISR context.
It is compiled with `-ffreestanding` on targets; no `CONFIG_*` beyond enabling
the module is required.
