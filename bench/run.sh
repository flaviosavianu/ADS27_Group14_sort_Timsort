#!/usr/bin/env bash
# Builds and runs all benchmarks. Run from anywhere: bash bench/run.sh
# Writes bench/results/results.csv and environment.txt, then draws the figures.
set -euo pipefail
cd "$(dirname "$0")/.."
REPS=${REPS:-11}
# Keep all runs on one core, if taskset is available.
PIN=""
command -v taskset >/dev/null && PIN="taskset -c 0"
FLAGS="-std=c++20 -O2 -Wall -Wextra -Werror -Isrc"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# Ablation variants: temporary copies of timsort.cpp with one change each.
sed 's/ms\.min_gallop = MIN_GALLOP;/ms.min_gallop = static_cast<std::size_t>(-1);/' \
    src/timsort.cpp > "$tmp/nogallop.cpp"
sed 's/std::size_t minrun = merge_compute_minrun(nremaining);/std::size_t minrun = nremaining < 64 ? nremaining : 32;/' \
    src/timsort.cpp > "$tmp/minrun32.cpp"
# Stop if a substitution did not apply.
! cmp -s src/timsort.cpp "$tmp/nogallop.cpp"
! cmp -s src/timsort.cpp "$tmp/minrun32.cpp"

g++ $FLAGS bench/benchmark.cpp src/timsort.cpp -o "$tmp/timsort"
g++ $FLAGS bench/benchmark.cpp "$tmp/nogallop.cpp" -o "$tmp/nogallop"
g++ $FLAGS bench/benchmark.cpp "$tmp/minrun32.cpp" -o "$tmp/minrun32"

mkdir -p bench/results bench/figures
out=bench/results/results.csv
$PIN "$tmp/timsort" timsort "$REPS" > "$out"
for v in nogallop minrun32; do $PIN "$tmp/$v" "$v" "$REPS" | tail -n +2 >> "$out"; done

{
    date -u +"date: %Y-%m-%d %H:%M UTC"
    echo "repetitions: $REPS"
    echo "compiler: $(g++ --version | head -n 1)"
    echo "flags: $FLAGS (no sanitizer)"
    echo "kernel: $(uname -sr)"
    lscpu | grep -E "Model name|^CPU\(s\)|L1d|L2|L3|Hypervisor"
} > bench/results/environment.txt

python3 bench/plot.py
