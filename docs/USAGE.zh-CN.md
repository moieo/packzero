# 使用方法

## 环境要求

- 任意符合标准的 C89 编译器（MSVC、GCC、Keil MDK AC5/AC6、Keil C51/C251、SDCC），不需要任何
  C99/C11 特性。
- 可选的主机工具：GNU Make、CMake、Meson 或 xmake。

## 集成

把两个文件复制到工程中，并把 `include/` 加入头文件搜索路径：

```text
include/packzero.h
src/packzero.c
```

与工程源码一起编译 `src/packzero.c`：

```sh
cc -std=c89 -Os -Iinclude your_app.c src/packzero.c -o your_app
```

Keil 或已有的 CMake/Make 工程，只需把 `src/packzero.c` 加入工程、把 `include/` 加入头文件
路径。不需要修改链接脚本：库不占用 `.data` 与 `.bss`。

### 作为子目录或 git submodule 引入

父工程可以直接从子目录或 git submodule 使用 packzero。作为子项目引入时，测试、示例与安装规则
保持关闭，已配置的 `PACKZERO_*` 功能宏会传递给使用方。

CMake：

```cmake
add_subdirectory(third_party/packzero)
target_link_libraries(app PRIVATE packzero::packzero)
```

Meson：

```meson
packzero_dep = dependency('packzero', fallback: ['packzero', 'packzero_dep'])
executable('app', 'main.c', dependencies: packzero_dep)
```

也可以直接获取声明的变量：

```meson
packzero_sp = subproject('packzero')
packzero_dep = packzero_sp.get_variable('packzero_dep')
```

xmake：

```lua
includes("third_party/packzero")

target("app")
    set_kind("binary")
    add_deps("packzero")
    add_files("main.c")
```

Make：

```make
include third_party/packzero/packzero.mk
.DEFAULT_GOAL := app
CFLAGS += $(PACKZERO_CFLAGS)

app: main.c $(PACKZERO_LIB)
	$(CC) $(CFLAGS) main.c $(PACKZERO_LIB) -o $@
```

`packzero.mk` 在 `PACKZERO_BUILD_DIR` 中构建静态库，并导出 `PACKZERO_INCLUDE_DIR`、
`PACKZERO_CFLAGS`、`PACKZERO_LDFLAGS` 与 `PACKZERO_LIB`。父工程不使用 Make 时，
可采用 `make -C third_party/packzero lib`。

## 构建库

| 工具 | 静态库 | 动态库 | 安装 |
| --- | --- | --- | --- |
| Make | `make lib` → `build/libpackzero.a` | `make shared` → `build/libpackzero.so` | `make install PREFIX=/usr/local` |
| CMake | `cmake -S . -B build && cmake --build build` | `cmake -S . -B build -DBUILD_SHARED_LIBS=ON && cmake --build build` | `cmake --install build --prefix /usr/local` |
| Meson | `meson setup build && meson compile -C build` | `meson setup build --default-library=shared && meson compile -C build` | — |
| xmake | `xmake f --kind=static && xmake` | `xmake f --kind=shared && xmake` | — |

CMake 的库目标名为 `packzero`，同时提供别名 `packzero::packzero`。

CMake 的功能选项与头文件默认值一致，可用 `-DPACKZERO_ENABLE_FLOAT=OFF`、`-DPACKZERO_ENABLE_INT64=OFF`、
`-DPACKZERO_USE_LIBC_MEMCPY=OFF` 等关闭。Meson 使用同名选项加 `enable_` 前缀（`-Denable_float=false`、
`-Duse_libc_memcpy=false`）。两者都提供 `build_tests` / `PACKZERO_BUILD_TESTS` 与 `build_examples` /
`PACKZERO_BUILD_EXAMPLES`。

## 快速开始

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

更多示例：

- [`examples/simple.c`](../examples/simple.c) —— 最小往返示例。
- [`examples/telemetry_demo.c`](../examples/telemetry_demo.c) —— 含二进制载荷的四字段遥测 map 与校验。

## 错误模型

每次 writer/reader 调用都会把第一个错误记录在上下文中。一旦失败，上下文停留在错误状态，后续调用为
空操作，因此可以先完整写入或解码一个对象，最后用 `packzero_writer_error()` /
`packzero_reader_error()` 检查一次。

| 错误码 | 含义 |
| --- | --- |
| `PACKZERO_OK` | 成功 |
| `PACKZERO_ERR_ARG` | 参数为 NULL 或非法 |
| `PACKZERO_ERR_TRUNCATED` | 输入在对象完整之前结束 |
| `PACKZERO_ERR_NO_SPACE` | 输出缓冲区不足 |
| `PACKZERO_ERR_TYPE` | 线上类型与请求的读取不匹配 |
| `PACKZERO_ERR_RANGE` | 数值超出所请求的整数或长度范围 |
| `PACKZERO_ERR_FORMAT` | 线上数据格式错误 |
| `PACKZERO_ERR_OVERFLOW` | 长度或偏移运算溢出 |

## API 概览

所有公开标识符均以 `packzero` 开头。单字节快速路径由头文件中的 `static inline` 函数实现，其余
函数位于 `src/packzero.c`。

| 分组 | 函数 |
| --- | --- |
| Writer | `packzero_writer_init`、`packzero_writer_size`、`packzero_writer_error`、`packzero_write_nil`、`packzero_write_bool`、`packzero_write_uint`、`packzero_write_int`、`packzero_write_u64`、`packzero_write_i64`、`packzero_write_float`、`packzero_write_double`、`packzero_write_str`、`packzero_write_cstr`、`packzero_write_bin`、`packzero_write_ext`、`packzero_write_timestamp`、`packzero_write_array_header`、`packzero_write_map_header` |
| Reader | `packzero_reader_init`、`packzero_reader_remaining`、`packzero_reader_error`、`packzero_peek_type`、`packzero_read_nil`、`packzero_read_bool`、`packzero_read_uint`、`packzero_read_int`、`packzero_read_u64`、`packzero_read_i64`、`packzero_read_float`、`packzero_read_double`、`packzero_read_str`、`packzero_read_bin`、`packzero_read_ext`、`packzero_read_timestamp`、`packzero_read_array_header`、`packzero_read_map_header` |
| 遍历 | `packzero_skip`、`packzero_validate` |
| 辅助 | `packzero_error_string`（需 `PACKZERO_ENABLE_ERROR_STRING=1`） |
| 类型 | `packzero_writer`、`packzero_reader`、`packzero_size_t`、`packzero_u8`/`i8`/`u16`/`i16`/`u32`/`i32`、`packzero_error_t`、`packzero_type_t` |

说明：

- `packzero_read_str()`、`packzero_read_bin()`、`packzero_read_ext()` 返回指向输入缓冲区的零拷贝指针，
  不复制载荷。
- `packzero_read_uint()` 接受任意能放入 32 位无符号整数的编码；`packzero_read_int()` 接受任意能放入
  32 位有符号整数的编码。64 位值通过可移植的 `(high, low)` 32 位字对读写，不依赖 64 位整数类型。
- 导出的 `*_slow` 符号是内联快路径的线下实现，自带缓冲区边界检查，可直接调用；内联公开包装函数
  额外完成 NULL 参数与错误锁存检查。

## 配置宏

所有开关均为可选，默认为全功能构建。

| 宏 | 默认值 | 作用 |
| --- | --- | --- |
| `PACKZERO_ENABLE_FLOAT` | 1 | float32 辅助函数 |
| `PACKZERO_ENABLE_FLOAT64` | 跟随 `FLOAT`（C51/C251、SDCC mcs51 以及 `double` 不足 8 字节的编译器为 0） | binary64 辅助函数 |
| `PACKZERO_ENABLE_INT64` | 1 | 64 位整数辅助函数（高低 32 位字） |
| `PACKZERO_ENABLE_EXT` | 1 | 扩展类型辅助函数 |
| `PACKZERO_ENABLE_TIMESTAMP` | 1 | timestamp 32/64/96 辅助函数 |
| `PACKZERO_ENABLE_ERROR_STRING` | 0 | 紧凑错误名字符串 |
| `PACKZERO_USE_LIBC_MEMCPY` | 1 | 载荷 ≥ 32 B 时使用 libc `memcpy`（0 = 不依赖 libc） |
| `PACKZERO_SIZE_TYPE` | `unsigned int` | 长度/容量类型（16 位 int 目标需要 > 64 KiB 时用 `packzero_u32`） |
| `PACKZERO_BIG_ENDIAN` | 自动 | 特殊目标上强制大端字节序 |

除核心功能外全部关闭即为精简构建（Cortex-M0+ `-Os` 下 2,928 B）。
