# RTOS 集成

packzero 不执行任何操作系统调用，不进行堆分配，不包含阻塞操作，也不保存全局或静态状态。
`packzero_writer` 与 `packzero_reader` 是调用方持有的值类型，因此编解码开销在裸机、主机进程与
任意 RTOS 任务中相同；RTOS 只在库外围增加调度与时钟开销。本页说明四种 RTOS 集成方式，以及
任务上下文与强制抢占条件下的测量结果。

## 集成方式

| RTOS | 集成 | 状态 | 目录 |
|---|---|---|---|
| FreeRTOS | 上游 POSIX 模拟器端口 | 已测量 | `ports/freertos/` |
| RT-Thread | `SConscript` + 原生线程 | 已提供移植 | `ports/rt-thread/` |
| Zephyr | 模块 + `native_sim` 样例 | 已提供移植 | `ports/zephyr/` |
| uC/OS-II/III | 任务 + tick 计时 | 已提供移植 | `ports/ucos/` |

四个端口共用同一份往返测试核心（`ports/rtos_roundtrip.h`），结果可直接跨 RTOS 与目标比较。

## FreeRTOS（POSIX 模拟器）

```text
FREERTOS,phase=throughput,iterations=200000,verified=200000,seconds=0.0106,ops_per_sec=18935164
FREERTOS,phase=throughput,stack_high_water_mark_bytes=2043
FREERTOS,phase=preemption,task=preempt1,iterations=30000,verified=30000,...ops_per_sec=22332
FREERTOS,phase=preemption,task=preempt2,iterations=30000,verified=30000,...ops_per_sec=22332
FREERTOS,shutdown,verified_total=260000
```

| 阶段 | 结果 |
|---|---|
| 吞吐（1 个任务，不主动让出） | 18,935,164 次往返/秒（200,000 次迭代，200,000 次校验通过），与裸机执行相同 |
| 抢占（2 个任务，每次操作调用 `taskYIELD()`） | 每个任务 22,332 次往返/秒；60,000/60,000 次校验通过 |
| 任务栈 | 高水位 2,043 B（模拟器任务；实际执行位于模拟器的 pthread 栈） |

吞吐与抢占结果的差异来自模拟器基于 pthread 的上下文切换开销。编解码不执行阻塞操作，也不在
操作之间保留状态。

## 资源占用

| 指标 | 数值 |
|---|---|
| 堆分配 | 0 |
| 阻塞调用 | 0 |
| 全局或静态状态 | 0 |
| 最大静态栈帧（Cortex-M0+） | 56 B |
| writer + reader 上下文（32 位目标） | 16 B + 12 B = 28 B |
| ISR 安全（写入固定缓冲区） | 是 |

## 移植说明

编解码不调用任何 RTOS 接口，因此在同一 CPU 上的周期数固定。将同一份代码移植到 RT-Thread、
Zephyr 或 uC/OS 时，差异仅在于 RTOS 在每次调用外围增加的上下文切换与 tick 开销，以及 RTOS
为任务预留的栈空间。仓库中的移植可用于在特定工具链与目标上复现相同的往返基准。