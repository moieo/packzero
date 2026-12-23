# packzero

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Language: ANSI C89](https://img.shields.io/badge/Language-ANSI%20C89-00599C.svg)](docs/PORTABILITY.zh-CN.md)
[![Zero allocation](https://img.shields.io/badge/Heap%20allocations-0-brightgreen.svg)](docs/USAGE.zh-CN.md)

[English](README.md) | **简体中文**

packzero 是一个零分配的 [MessagePack](https://msgpack.org/) 编解码库，面向 8 位到 64 位 MCU、
实时操作系统与服务器，使用可移植的 ANSI C89 编写。

## 特性

- 完整支持 MessagePack 格式：nil、bool、整数、float、str、bin、array、map、ext 与 timestamp。
- 零堆分配、零递归、零全局状态。
- 占用小：32 位目标上 writer 16 字节、reader 12 字节；Cortex-M0+ `-Os` 下 ROM 4.4 KiB。
- 纯 ANSI C89，不依赖任何库；已在 MSVC、MinGW-w64 GCC、Keil MDK AC5/AC6、Keil C51/C251、SDCC 与 RISC-V GCC 上验证。
- 编译期开关控制 float、float64、int64、ext、timestamp、错误名字符串与 libc `memcpy`。
- 支持 Make、CMake、Meson、xmake，可构建静态库与动态库。
- 提供 FreeRTOS、RT-Thread、Zephyr 与 uC/OS 移植。
- MIT 开源协议。

## 快速开始

把 `include/packzero.h` 与 `src/packzero.c` 复制到工程中，或直接构建库：

| Make | CMake | Meson | xmake |
| --- | --- | --- | --- |
| `make lib` | `cmake -S . -B build && cmake --build build` | `meson setup build && meson compile -C build` | `xmake f --kind=static && xmake` |

```c
#include "packzero.h"

int main(void)
{
    unsigned char buf[64];
    packzero_writer w;
    packzero_reader r;
    const packzero_u8 *key;
    packzero_size_t klen;
    packzero_size_t n;
    packzero_u32 id = 0;
    int ok = 0;

    /* 编码 {"id": 1001, "ok": true} */
    packzero_writer_init(&w, buf, (packzero_size_t)sizeof buf);
    packzero_write_map_header(&w, 2);
    packzero_write_cstr(&w, "id");
    packzero_write_uint(&w, 1001);
    packzero_write_cstr(&w, "ok");
    packzero_write_bool(&w, 1);
    if (packzero_writer_error(&w) != PACKZERO_OK) {
        return 1;
    }

    /* 零拷贝解码 */
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    packzero_read_map_header(&r, &n);
    packzero_read_str(&r, &key, &klen); /* "id" */
    packzero_read_uint(&r, &id);        /* 1001 */
    packzero_skip(&r);                  /* "ok" */
    packzero_read_bool(&r, &ok);        /* true */

    return (packzero_reader_error(&r) == PACKZERO_OK && id == 1001 && ok == 1) ? 0 : 1;
}
```

## 目录结构

```text
packzero/
├── include/     公共头文件
├── src/         库实现
├── examples/    示例程序
├── tests/       测试程序
├── bench/       基准程序
├── ports/       RTOS 移植
├── scripts/     辅助脚本
└── docs/        文档
```

构建文件（`Makefile`、`packzero.mk`、`CMakeLists.txt`、`meson.build`、`xmake.lua`）位于仓库根目录。

## 文档

- [使用方法](docs/USAGE.zh-CN.md) · [English](docs/USAGE.md)
- [可移植性](docs/PORTABILITY.zh-CN.md) · [English](docs/PORTABILITY.md)
- [性能基准](docs/BENCHMARKS.zh-CN.md) · [English](docs/BENCHMARKS.md)
- [RTOS 移植](docs/RTOS.zh-CN.md) · [English](docs/RTOS.md)
- [安全](SECURITY.md) · [更新日志](CHANGELOG.md) · [贡献指南](CONTRIBUTING.md)

## 致谢

packzero 感谢 MessagePack 社区，以及在格式设计与独立对比基准中提供参考的开源实现：[mpack](https://github.com/ludocode/mpack)（MIT）、[msgpack-c](https://github.com/msgpack/msgpack-c)（Boost Software License 1.0）、[CMP](https://github.com/camgunz/cmp)（MIT）与 [CWPack](https://github.com/clwi/CWPack)（MIT）。它们的许可证仅适用于各自代码，本仓库不包含其任何源码。

## 开源协议

[MIT](LICENSE)
