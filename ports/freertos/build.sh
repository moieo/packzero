#!/usr/bin/env bash
# Build the packzero FreeRTOS (POSIX simulator) benchmark.
# Requires a FreeRTOS-Kernel checkout:
#   FREERTOS_KERNEL=/path/to/FreeRTOS-Kernel ./build.sh
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
KERNEL="${FREERTOS_KERNEL:-}"
OUT="${OUT:-/tmp/packzero_freertos}"

if [ -z "$KERNEL" ] || [ ! -f "$KERNEL/tasks.c" ]; then
    echo "error: set FREERTOS_KERNEL to a FreeRTOS-Kernel checkout (containing tasks.c)" >&2
    exit 1
fi

POSIX_PORT="$KERNEL/portable/ThirdParty/GCC/Posix"
CFLAGS="-std=gnu99 -O2 -g -pthread -Wall -Wextra -Werror"
INCLUDES="-I$KERNEL/include -I$POSIX_PORT -I$HERE -I$ROOT/include"

mkdir -p "$OUT"

# FreeRTOS kernel + POSIX port + heap.
"${CC:-cc}" $CFLAGS $INCLUDES -c "$KERNEL/tasks.c"        -o "$OUT/tasks.o"
"${CC:-cc}" $CFLAGS $INCLUDES -c "$KERNEL/queue.c"        -o "$OUT/queue.o"
"${CC:-cc}" $CFLAGS $INCLUDES -c "$KERNEL/list.c"         -o "$OUT/list.o"
"${CC:-cc}" $CFLAGS $INCLUDES -c "$KERNEL/timers.c"       -o "$OUT/timers.o"
"${CC:-cc}" $CFLAGS $INCLUDES -c "$KERNEL/event_groups.c" -o "$OUT/event_groups.o"
"${CC:-cc}" $CFLAGS $INCLUDES -c "$KERNEL/stream_buffer.c" -o "$OUT/stream_buffer.o"
"${CC:-cc}" $CFLAGS $INCLUDES -c "$POSIX_PORT/port.c"     -o "$OUT/port.o"
"${CC:-cc}" $CFLAGS $INCLUDES -D_GNU_SOURCE -c "$POSIX_PORT/utils/wait_for_event.c" -o "$OUT/wait_for_event.o"
"${CC:-cc}" $CFLAGS $INCLUDES -c "$KERNEL/portable/MemMang/heap_4.c" -o "$OUT/heap_4.o"

# packzero library + benchmark.
"${CC:-cc}" $CFLAGS $INCLUDES -c "$ROOT/src/packzero.c" -o "$OUT/packzero.o"
"${CC:-cc}" $CFLAGS $INCLUDES -c "$HERE/main.c"         -o "$OUT/main.o"

"${CC:-cc}" -pthread \
    "$OUT/tasks.o" "$OUT/queue.o" "$OUT/list.o" "$OUT/timers.o" \
    "$OUT/event_groups.o" "$OUT/stream_buffer.o" "$OUT/port.o" \
    "$OUT/wait_for_event.o" "$OUT/heap_4.o" "$OUT/packzero.o" "$OUT/main.o" \
    -o "$OUT/packzero_freertos_bench"

echo "built: $OUT/packzero_freertos_bench"
echo "run:   $OUT/packzero_freertos_bench"
