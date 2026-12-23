#!/usr/bin/env bash
# Build host and Cortex-M0+ objects for all five libraries and record ROM/RAM/stack data.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

CC="${CC:-gcc}"
ARM_CC="${ARM_CC:-}"
SIZE_BIN="${SIZE_BIN:-size}"
RESULTS="$ROOT/results"
HOST_DIR="$ROOT/build/size_host"
ARM_DIR="$ROOT/build/size_arm"
STACK_DIR="$ROOT/build/stack_arm"
PROBE_DIR="$ROOT/build/arm_probe"
mkdir -p "$RESULTS" "$HOST_DIR" "$ARM_DIR" "$STACK_DIR" "$PROBE_DIR"

# Comparison baselines (mpack, CMP, CWPack, msgpack-c) are not bundled with this
# repository. Point PACKZERO_BASELINES at a directory that contains them.
TP="${PACKZERO_BASELINES:-$ROOT/../third_party}"
if [ ! -f "$TP/mpack/src/mpack.h" ] || [ ! -f "$TP/cmp/cmp.h" ] || [ ! -f "$TP/CWPack/src/cwpack.h" ] || [ ! -f "$TP/msgpack-c/include/msgpack.h" ]; then
    echo "size_report: comparison baselines not found in $TP" >&2
    echo "Place mpack 1.1, CMP 20, CWPack 1.4 and msgpack-c 8.0 there, or set PACKZERO_BASELINES=<dir>." >&2
    exit 1
fi
MPACK_INC="-I$TP/mpack/src"
CMP_INC="-I$TP/cmp"
CW_INC="-I$TP/CWPack/src"
MC_INC="-I$TP/msgpack-c/include"
MPACK_SRCS="mpack-common mpack-platform mpack-reader mpack-writer mpack-expect mpack-node"
MC_SRCS="objectc unpack version vrefbuffer zone"

HOST_FLAGS="-Os -DNDEBUG -fno-stack-protector"
ARM_FLAGS="-mcpu=cortex-m0plus -mthumb -Os -ffreestanding -fno-stack-protector -DNDEBUG"
ARM_STRICT="-std=c89 -pedantic-errors -Wall -Wextra -Werror"

# ---- Host objects ----
$CC $HOST_FLAGS -Iinclude -c src/packzero.c -o "$HOST_DIR/packzero.o"
for f in $MPACK_SRCS; do
    $CC $HOST_FLAGS $MPACK_INC -c "$TP/mpack/src/$f.c" -o "$HOST_DIR/$f.o"
done
$CC $HOST_FLAGS $CMP_INC -c "$TP/cmp/cmp.c" -o "$HOST_DIR/cmp.o"
$CC $HOST_FLAGS $CW_INC -c "$TP/CWPack/src/cwpack.c" -o "$HOST_DIR/cwpack.o"
for f in $MC_SRCS; do
    $CC $HOST_FLAGS $MC_INC -c "$TP/msgpack-c/src/$f.c" -o "$HOST_DIR/mp_$f.o"
done
$SIZE_BIN "$HOST_DIR"/*.o > "$RESULTS/size_host_objects.txt"

python3 - "$RESULTS/size_host_objects.txt" "$RESULTS/size_host.csv" <<'PY'
import csv, sys
rows = {}
for line in open(sys.argv[1]):
    p = line.split()
    if len(p) >= 6 and p[-1].endswith('.o'):
        rows[p[-1].split('/')[-1]] = (int(p[0]), int(p[1]), int(p[2]))
groups = [
    ('packzero-1.0', ['packzero.o']),
    ('mpack-1.1 (reader+writer core)', ['mpack-common.o', 'mpack-platform.o', 'mpack-reader.o', 'mpack-writer.o']),
    ('mpack-1.1 (all 6 objects)', ['mpack-common.o', 'mpack-platform.o', 'mpack-reader.o', 'mpack-writer.o', 'mpack-expect.o', 'mpack-node.o']),
    ('msgpack-c-8.0', ['mp_objectc.o', 'mp_unpack.o', 'mp_version.o', 'mp_vrefbuffer.o', 'mp_zone.o']),
    ('CMP-20', ['cmp.o']),
    ('CWPack-1.4', ['cwpack.o']),
]
with open(sys.argv[2], 'w', newline='') as f:
    w = csv.writer(f)
    w.writerow(['library', 'text', 'data', 'bss', 'total'])
    for name, files in groups:
        t = sum(rows[x][0] for x in files)
        d = sum(rows[x][1] for x in files)
        b = sum(rows[x][2] for x in files)
        w.writerow([name, t, d, b, t + d + b])
PY

# ---- ARM Cortex-M0+ objects ----
if ! command -v "$ARM_CC" >/dev/null 2>&1; then
    echo "ARM toolchain '$ARM_CC' not found; ARM measurements skipped." > "$RESULTS/size_arm_skipped.txt"
    exit 0
fi
ARM_PREFIX="$(dirname "$(command -v "$ARM_CC")")/$(basename "$ARM_CC" | sed 's/gcc$//')"
ARM_SIZE="${ARM_PREFIX}size"
[ -x "$ARM_SIZE" ] || ARM_SIZE="$ARM_CC -print-memory-usage"
ARM_OBJCOPY="${ARM_PREFIX}objcopy"

$ARM_CC $ARM_FLAGS $ARM_STRICT -Iinclude -c src/packzero.c -o "$ARM_DIR/packzero.o"
$ARM_CC $ARM_FLAGS $ARM_STRICT -DPACKZERO_USE_LIBC_MEMCPY=0 -Iinclude -c src/packzero.c -o "$ARM_DIR/packzero_nolibc.o"
$ARM_CC $ARM_FLAGS $ARM_STRICT -DPACKZERO_ENABLE_FLOAT=0 -DPACKZERO_ENABLE_FLOAT64=0 -DPACKZERO_ENABLE_INT64=0 -DPACKZERO_ENABLE_EXT=0 -DPACKZERO_ENABLE_TIMESTAMP=0 -DPACKZERO_USE_LIBC_MEMCPY=0 -Iinclude -c src/packzero.c -o "$ARM_DIR/packzero_min.o"
for f in $MPACK_SRCS; do
    $ARM_CC $ARM_FLAGS $MPACK_INC -c "$TP/mpack/src/$f.c" -o "$ARM_DIR/$f.o"
done
$ARM_CC $ARM_FLAGS $CMP_INC -c "$TP/cmp/cmp.c" -o "$ARM_DIR/cmp.o"
$ARM_CC $ARM_FLAGS $CW_INC -c "$TP/CWPack/src/cwpack.c" -o "$ARM_DIR/cwpack.o"
for f in $MC_SRCS; do
    $ARM_CC $ARM_FLAGS $MC_INC -c "$TP/msgpack-c/src/$f.c" -o "$ARM_DIR/mp_$f.o"
done
$ARM_SIZE "$ARM_DIR"/*.o > "$RESULTS/size_arm_objects.txt"

python3 - "$RESULTS/size_arm_objects.txt" "$RESULTS/size_arm.csv" <<'PY'
import csv, sys
rows = {}
for line in open(sys.argv[1]):
    p = line.split()
    if len(p) >= 6 and p[-1].endswith('.o'):
        rows[p[-1].split('/')[-1]] = (int(p[0]), int(p[1]), int(p[2]))
groups = [
    ('packzero-1.0 (full, memcpy)', ['packzero.o']),
    ('packzero-1.0 (full, no libc)', ['packzero_nolibc.o']),
    ('packzero-1.0 (minimal)', ['packzero_min.o']),
    ('mpack-1.1 (reader+writer core)', ['mpack-common.o', 'mpack-platform.o', 'mpack-reader.o', 'mpack-writer.o']),
    ('mpack-1.1 (all 6 objects)', ['mpack-common.o', 'mpack-platform.o', 'mpack-reader.o', 'mpack-writer.o', 'mpack-expect.o', 'mpack-node.o']),
    ('msgpack-c-8.0', ['mp_objectc.o', 'mp_unpack.o', 'mp_version.o', 'mp_vrefbuffer.o', 'mp_zone.o']),
    ('CMP-20', ['cmp.o']),
    ('CWPack-1.4', ['cwpack.o']),
]
with open(sys.argv[2], 'w', newline='') as f:
    w = csv.writer(f)
    w.writerow(['library', 'text', 'data', 'bss', 'total'])
    for name, files in groups:
        t = sum(rows[x][0] for x in files)
        d = sum(rows[x][1] for x in files)
        b = sum(rows[x][2] for x in files)
        w.writerow([name, t, d, b, t + d + b])
PY

# ---- Static stack frame probes ----
SU_ARM_FLAGS="$ARM_FLAGS -fstack-usage -w"
$ARM_CC $SU_ARM_FLAGS -Iinclude -c src/packzero.c -o "$STACK_DIR/packzero.o"
for f in $MPACK_SRCS; do
    $ARM_CC $SU_ARM_FLAGS $MPACK_INC -c "$TP/mpack/src/$f.c" -o "$STACK_DIR/$f.o"
done
$ARM_CC $SU_ARM_FLAGS $CMP_INC -c "$TP/cmp/cmp.c" -o "$STACK_DIR/cmp.o"
$ARM_CC $SU_ARM_FLAGS $CW_INC -c "$TP/CWPack/src/cwpack.c" -o "$STACK_DIR/cwpack.o"
for f in $MC_SRCS; do
    $ARM_CC $SU_ARM_FLAGS $MC_INC -c "$TP/msgpack-c/src/$f.c" -o "$STACK_DIR/mp_$f.o"
done

python3 - "$STACK_DIR" "$RESULTS/stack_arm.csv" <<'PY'
import csv, glob, os, sys
d = sys.argv[1]
groups = [
    ('packzero-1.0', ['packzero.su']),
    ('mpack-1.1', ['mpack-common.su', 'mpack-platform.su', 'mpack-reader.su', 'mpack-writer.su', 'mpack-expect.su', 'mpack-node.su']),
    ('msgpack-c-8.0', ['mp_objectc.su', 'mp_unpack.su', 'mp_version.su', 'mp_vrefbuffer.su', 'mp_zone.su']),
    ('CMP-20', ['cmp.su']),
    ('CWPack-1.4', ['cwpack.su']),
]
with open(sys.argv[2], 'w', newline='') as f:
    w = csv.writer(f)
    w.writerow(['library', 'max_single_frame_bytes', 'function'])
    for name, files in groups:
        best = (-1, '')
        for fn in files:
            path = os.path.join(d, fn)
            if not os.path.exists(path):
                continue
            for line in open(path, errors='replace'):
                parts = line.rstrip('\n').split('\t')
                if len(parts) >= 2 and parts[1].split()[0].isdigit():
                    size = int(parts[1].split()[0])
                    if size > best[0]:
                        best = (size, parts[0].split(':')[-1])
        w.writerow([name, best[0], best[1]])
PY

# ---- Context structure sizes on Cortex-M0+ ----
cat > "$PROBE_DIR/size_probe.c" <<'EOF'
#include "packzero.h"
#include "mpack.h"
#include "cmp.h"
#include "cwpack.h"
#include "msgpack.h"
const unsigned long probe_sizes[] = {
    sizeof(packzero_writer), sizeof(packzero_reader),
    sizeof(mpack_writer_t), sizeof(mpack_reader_t),
    sizeof(msgpack_packer), sizeof(msgpack_unpacked),
    sizeof(cmp_ctx_t), sizeof(cw_pack_context), sizeof(cw_unpack_context),
    sizeof(packzero_u32), sizeof(packzero_size_t), sizeof(void *)
};
EOF
$ARM_CC $ARM_FLAGS -w -Iinclude $MPACK_INC $CMP_INC $CW_INC $MC_INC -c "$PROBE_DIR/size_probe.c" -o "$PROBE_DIR/size_probe.o"
if [ -x "$ARM_OBJCOPY" ]; then
    "$ARM_OBJCOPY" -O binary --only-section=.rodata "$PROBE_DIR/size_probe.o" "$PROBE_DIR/rodata.bin"
    WORDS=$(od -An -v -tu4 -w4 -N48 "$PROBE_DIR/rodata.bin" | tr -s ' ' '\n' | sed '/^$/d' | paste -sd, -)
    python3 - "$RESULTS/context_arm.csv" "$WORDS" <<'PY'
import csv, sys
vals = [int(x) for x in sys.argv[2].split(',')]
names = ['packzero_writer', 'packzero_reader', 'mpack_writer', 'mpack_reader',
         'msgpack_c_packer', 'msgpack_c_unpacked', 'cmp_ctx', 'cwpack_pack_ctx',
         'cwpack_unpack_ctx', 'packzero_u32', 'packzero_size_t', 'void_ptr']
with open(sys.argv[1], 'w', newline='') as f:
    w = csv.writer(f)
    w.writerow(['type', 'bytes'])
    for n, v in zip(names, vals):
        w.writerow([n, v])
PY
fi

echo "Size/stack/context data written to $RESULTS"