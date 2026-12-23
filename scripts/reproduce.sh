#!/usr/bin/env bash
# Rebuild and rerun every verification, benchmark and size measurement.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
mkdir -p results
if [ -z "${ARM_CC:-}" ]; then
    if command -v arm-none-eabi-gcc >/dev/null 2>&1; then
        ARM_CC="arm-none-eabi-gcc"
    else
        ARM_CC="arm-none-eabi-gcc"
    fi
fi
export ARM_CC

{
    echo "date_utc=$(date -u +%Y-%m-%dT%H:%M:%SZ)"
    uname -a
    (grep -m1 'model name' /proc/cpuinfo || true)
    echo "nproc=$(nproc || true)"
    gcc --version | head -n 1
    g++ --version | head -n 1
    if command -v "$ARM_CC" >/dev/null 2>&1; then
        "$ARM_CC" --version | head -n 1
    else
        echo "ARM_CC=$ARM_CC (not found, ARM measurements skipped)"
    fi
    python3 --version
} > results/environment.txt

make clean
make test test-asan matrix stress brute audit demo
make bench

for i in 1 2 3; do
    ./build/bench/bench_compare > "results/bench_run${i}.csv"
done
python3 scripts/median_bench.py results/bench_median.csv results/bench_meta.txt results/bench_run1.csv results/bench_run2.csv results/bench_run3.csv
cat results/bench_median.csv

make mt
make size
echo "Reproduction complete. Results are in $ROOT/results"
