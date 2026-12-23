# 可移植性

packzero 面向 C89 编译器与 8/16/32/64 位目标编写，从 8051 固件到多核服务器均可使用。
本页列出语言层面的保证、已验证的工具链，以及集成前需要了解的编译器注意事项。

## 语言保证

- 纯 **ANSI C89**：不使用 `<stdint.h>`、`<stdbool.h>`、`<stdlib.h>`、`long long`、变长数组、
  复合字面量、`//` 注释或声明与语句混排。
- 函数定义使用 ANSI C89 原型并保留 K&R 大括号与缩进风格，因此在拒绝旧式 K&R 定义的 MSVC 上
  也能按 C89 编译。
- 只包含 `<limits.h>` 与可选的 `<string.h>`（SDCC 使用 `<stddef.h>`）。定义
  `PACKZERO_USE_LIBC_MEMCPY=0` 可得到完全不依赖 libc 的构建。
- 不使用堆、不使用递归、没有全局或静态可变状态：`.data = .bss = 0`。
- `PACKZERO_INLINE` 在 MSVC 与 IAR 上展开为 `static __inline`，GCC/Clang 上为
  `static __inline__`，Keil C51/C251、SDCC 等编译器上退化为 `static`。
- 字节序通过 `_MSC_VER` 与 `__BYTE_ORDER__` 自动检测；特殊目标可定义 `PACKZERO_BIG_ENDIAN` 覆盖。
- `packzero_size_t` 默认为 `unsigned int`。在 `int` 为 16 位（C51、SDCC mcs51、AVR）的
  目标上，如需处理超过 64 KiB 的缓冲区，定义 `PACKZERO_SIZE_TYPE=packzero_u32`。
- `PACKZERO_ENABLE_FLOAT64` 在 C51/C251 以及 `double` 不足 8 字节的编译器上默认为 0，包括
  SDCC mcs51。
- 标识符避开 C51/C251 的存储空间关键字（`data`、`code`、`xdata`、`pdata`、`idata`、`bdata`）。

## 已验证工具链

以下配置在编译器支持的情况下均以“警告即错误”编译。

| 工具链 | 目标 | 关键选项 | 结果 |
| --- | --- | --- | --- |
| MSVC | x64、x86 | `/std:c11`、`/std:c17`、传统 C 模式、`/Za`、`/W4 /WX` | 0 警告；全部测试通过；示例、静态库、动态库通过 |
| MinGW-w64 GCC（UCRT） | x86-64 | `-std=c99 -O2 -Wall -Wextra -Werror`；`-std=c89 -pedantic-errors -Wdeclaration-after-statement` | 0 警告；`memcpy` 开/关两种配置全部测试通过 |
| MinGW-w64 GCC（MSVCRT） | x86-64 | 同上 | 0 警告；全部测试通过 |
| Keil MDK AC5（armcc） | Cortex-M0+/M3/M4 | `--c90 --strict --diag_error=warning`，`-O2`/`-O3`/`-Ospace` | 0 警告 0 错误 |
| Keil MDK AC6（armclang） | Cortex-M0+/M3/M4 | `-std=c90 -pedantic-errors -Wall -Wextra -Werror -ffreestanding`，`-O2`/`-Oz`/`-O3` | 0 警告 0 错误；含无 libc 与精简配置、C++14 头文件检查 |
| Keil C51 | 8051（SMALL/LARGE） | 默认优化 | 0 警告 0 错误；LARGE 链接 0 错误（`code=24001 xdata=630 data=9`） |
| Keil C251 | 80251（SMALL/LARGE） | 默认优化 | 0 错误（5 条预期的 `C174` 未引用静态函数警告）；LARGE 链接 0 错误（`code=13606 xdata=384 data=8`） |
| SDCC | 8051（mcs51）、Z80、STM8 | `-mmcs51 --std=c90 --model-large --stack-auto --opt-code-size --Werror --disable-warning=110 --disable-warning=126`；`-mz80`、`-mstm8` 编译 | 0 警告 0 错误；全功能、无 libc 与精简配置通过；mcs51 LARGE 链接 0 错误（`ROM 36678`） |
| RISC-V GCC（xPack） | rv32imac、rv32imc、rv32ec、rv64gc | `-std=c89 -pedantic-errors -Wall -Wextra -Werror -ffreestanding`，`-Os`/`-O2`/`-O3` | 0 警告；全功能、无 libc 与精简配置通过；C++11 头文件、测试与示例均可编译；`-nostdlib` 裸机链接未定义符号为 0 |
| RISC-V GCC（WCH MounRiver） | rv32imac、rv32ec | 同上 | 0 警告；全功能构建通过 |

## 编译器注意事项

- **Keil C51/C251 存储模型**：局部变量默认位于 `DATA`。全功能构建请用 `LARGE` 模型链接，或扩大
  `DATA`；默认 SMALL 模型配合标准启动文件链接时会超出 `DATA` 几个字节。
- **C251 的 `double` 为 32 位**，因此其 binary64 辅助函数默认关闭；`float` 辅助函数仍可用。
- **C251 内联函数**：C251 不支持 `__inline`，`PACKZERO_INLINE` 退化为 `static`，因此某个编译单元
  未使用的头文件辅助函数会出现预期的 `C174` 警告。
- **SDCC**：mcs51 上 `double` 为 32 位，因此 binary64 辅助函数默认关闭。SDCC 上
  `packzero_float_arg` 为 `float`（其他编译器为 `double`），与 `packzero_write_float` 的 SDCC
  浮点模型一致。`PACKZERO_INLINE` 退化为 `static`。SDCC 的 `<string.h>` 不符合 C90，因此库源码
  直接使用 `<stddef.h>` 声明 `memcpy`。mcs51 全功能构建使用 `--model-large --stack-auto` 链接，
  因为默认静态局部变量分配会超出内部 RAM。验证时关闭 SDCC 优化器警告 110 与 126。
- **RISC-V**：构建为小端，且不使用任何目标相关代码。rv32imac `-Os` 下 `-fstack-usage` 报告最大
  单帧栈为 64 字节（`packzero_read_timestamp`）。软浮点全功能构建仅引用 `memcpy` 与 libgcc 辅助
  函数 `__extendsfdf2`/`__truncdfsf2`；无 libc 构建不引用任何 libc 符号，可用
  `-nostdlib -nostartfiles -lgcc` 链接。

### 固件 ROM

ARM 工具链的数据由 `fromelf --text -z` 测得，RISC-V 取自 GNU `size`（`text` 含 `.rodata`），
C51/C251 取自编译器列表文件，SDCC 取自编译器目标文件的 CSEG 段大小，单位为字节。

| 编译器 | 目标 / 选项 | 代码（B） | 内联数据（B） | RO 数据（B） | 说明 |
| --- | --- | ---: | ---: | ---: | --- |
| ARMCC | Cortex-M0+ `-O2` | 4,654 | 80 | 0 | 全功能 |
| ARMCC | Cortex-M0+ `-O3` | 4,666 | 84 | 0 | 全功能 |
| ARMCC | Cortex-M0+ `-O2`，`PACKZERO_USE_LIBC_MEMCPY=0` | 4,642 | 78 | 0 | 无 libc |
| ARMCC | Cortex-M0+ `-O2`，精简配置 | 3,302 | 62 | 0 | 关 float/float64/int64/ext/timestamp |
| ARMCC | Cortex-M3 `-O2` | 4,540 | 46 | 0 | 全功能 |
| ARMCC | Cortex-M4 `-O3` | 4,516 | 44 | 0 | 全功能 |
| armclang | Cortex-M0+ `-O2` | 6,238 | 96 | 304 | 全功能 |
| armclang | Cortex-M0+ `-Oz` | 4,708 | 84 | 368 | 全功能 |
| armclang | Cortex-M0+ `-O2`，无 libc | 6,446 | 92 | 304 | 无 libc |
| armclang | Cortex-M0+ `-Oz`，精简配置 | 3,166 | 64 | 224 | 精简 |
| armclang | Cortex-M3 `-O2` | 6,210 | 68 | 304 | 全功能 |
| armclang | Cortex-M4 `-O3` | 6,902 | 56 | 312 | 全功能 |
| C51 | 8051 SMALL（默认） | 13,734 | — | — | `DATA`（可覆盖）669 B |
| C51 | 8051 LARGE | 19,003 | — | — | `XDATA`（可覆盖）669 B |
| C251 | 80251 SMALL（默认） | 8,060 | — | — | `DATA`（可覆盖）238 B |
| C251 | 80251 LARGE | 11,797 | — | — | `XDATA`（可覆盖）381 B |
| SDCC | 8051 mcs51 LARGE `--stack-auto` | 29,907 | — | — | 全功能 |
| SDCC | 8051 mcs51 LARGE `--stack-auto`，无 libc | 29,818 | — | — | 无 libc |
| SDCC | 8051 mcs51 LARGE `--stack-auto`，精简配置 | 24,112 | — | — | 关 float/float64/int64/ext/timestamp/错误字符串 |
| xpack GCC | rv32imac `-Os` | 6,274 | — | — | 全功能 |
| xpack GCC | rv32imac `-O2` | 7,090 | — | — | 全功能 |
| xpack GCC | rv32imac `-O3` | 9,136 | — | — | 全功能 |
| xpack GCC | rv32imac `-Os`，`PACKZERO_USE_LIBC_MEMCPY=0` | 6,232 | — | — | 无 libc |
| xpack GCC | rv32imac `-Os`，精简配置 | 4,140 | — | — | 关 float/float64/int64/ext/timestamp |
| xpack GCC | rv32imc `-Os` | 6,274 | — | — | 全功能 |
| xpack GCC | rv32ec `-Os` | 6,174 | — | — | 全功能，ilp32e |
| xpack GCC | rv64gc `-Os` | 6,492 | — | — | 全功能，lp64d |
| WCH GCC | rv32imac `-Os` | 6,366 / 6,274 | — | — | 全功能，两代工具链 |
| WCH GCC | rv32ec `-Os` | 6,308 / 6,174 | — | — | 全功能，两代工具链 |

ARMCC 把字符串常量计入代码区（`RO 数据 = 0`），armclang 单独列出。所有 RISC-V 与 SDCC 构建的
`.data = .bss = 0`。

## RTOS 移植

| RTOS | 集成方式 | 状态 | 目录 |
| --- | --- | --- | --- |
| FreeRTOS | 上游 POSIX 模拟器端口 | 已测量 | `ports/freertos/` |
| RT-Thread | `SConscript` + 原生线程 | 已提供移植 | `ports/rt-thread/` |
| Zephyr | 模块 + `native_sim` 样例 | 已提供移植 | `ports/zephyr/` |
| uC/OS-II/III | 任务 + tick 计时 | 已提供移植 | `ports/ucos/` |

四个端口共用同一份往返测试核心（`ports/rtos_roundtrip.h`）。编解码不调用任何操作系统接口、不做
分配、不保存全局状态，因此同一 CPU 上的开销在任何 RTOS 上都相同，差异只来自调用之外的调度开销。
FreeRTOS 测量数据与集成细节见 [RTOS.zh-CN.md](RTOS.zh-CN.md)。