# ADS27_Group14_sort_Timsort
Timsort reconstruction - ADS 2026-27 Algorithmic Heritage, Group 14

## Group members

| Name | Student ID |
|---|---|
| Savianu Flavio Gabriel | 261755 |
| Rocco Daoglio | 261529 |

## Files

| File | Content |
|---|---|
| `src/metrics.hpp` | official course header (not modified) |
| `src/timsort.hpp` | `SortBuffer` class and the `sort` declaration |
| `src/timsort.cpp` | `SortBuffer` and the Timsort implementation |
| `tests/test.cpp` | correctness tests |
| `bench/` | benchmarks, plotting script, results and figures |
| `REPORT.md` | the report |

## Requirements

Linux (on Windows: WSL Ubuntu), g++ 12 or newer. CMake 3.20 or newer for the CMake build.
On Windows, type `wsl` in the terminal first and run the commands below inside it:
MinGW g++ has no AddressSanitizer and fails with `cannot find -lasan`.

## Build and run the tests

With g++ directly, from the repository folder:

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Werror -fsanitize=address -Isrc tests/test.cpp src/timsort.cpp -o test
./test
```

With CMake:

```sh
cmake -S . -B build
cmake --build build
./build/test
```

Both builds use AddressSanitizer, so a memory leak or a bad memory access stops the program with an error.

## Benchmarks

Needs Linux (or WSL), g++ and Python 3 with matplotlib
(`sudo apt install g++ python3-matplotlib`). From the repository folder:

```sh
bash bench/run.sh
```

It overwrites `bench/results/` and `bench/figures/`. The numbers in REPORT.md, section 7, come from
the committed files; times change from machine to machine.

## Expected output

```
1 3 5 8 9
63 32 33 33
random tests failed: 0
sorted:     49 0
descending: 49 25
all equal:  49 0
descending result wrong: 0
big random tests failed: 0
merge_hi test wrong: 0
peak temp <= n/2: 1, allocations: 15
sorted 100000: 99999 0
trim blocks: 0 0
trim overlap: 0 996
gallop blocks: 0 2271
merge A with B: 0 596
last run of one wrong: 0
negative numbers wrong: 0
rule of five: 1 1 1
failed checks: 0
```

What each line checks is explained in REPORT.md, section 5.

## Effort division

| Part | Who |
|---|---|
| Implementation (SortBuffer, Timsort, metrics) | Savianu Flavio Gabriel |
| Reconstruction and pseudocode (REPORT section 3) | Savianu Flavio Gabriel |
| Testing (REPORT section 5) | Savianu Flavio Gabriel |
| Documentation and build (README, CMakeLists.txt) | Savianu Flavio Gabriel |
| Sources and bibliography (REPORT section 1) | Rocco Daoglio |
| Historical context (REPORT section 2) | Rocco Daoglio |
| Complexity and performance analysis (REPORT sections 6–7) | Rocco Daoglio |
| Experiments and benchmarks | Rocco Daoglio |
| Legacy (REPORT section 8) | Rocco Daoglio |
