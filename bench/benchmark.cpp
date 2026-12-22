// Benchmark for our Timsort against std::stable_sort and std::sort.
// Usage: benchmark <variant-name> <repetitions>   (CSV on standard output)
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <random>

#include "timsort.hpp"

namespace {

const char* const KINDS[] = {"random", "ascending", "descending", "equal", "3swaps",
                             "append10", "replace1pct", "4values", "runs1000"};

void generate(int* a, std::size_t n, const char* kind, std::uint64_t seed) {
    std::mt19937_64 rng(seed);
    auto value = [&] { return static_cast<int>(rng() % 1000000000ULL); };
    auto pos = [&] { return static_cast<std::size_t>(rng() % n); };
    auto is = [&](const char* k) { return std::strcmp(kind, k) == 0; };

    for (std::size_t i = 0; i < n; i++) a[i] = value();
    if (is("random")) return;
    if (is("equal")) { std::fill(a, a + n, 7); return; }
    if (is("4values")) {
        for (std::size_t i = 0; i < n; i++) a[i] %= 4;
        return;
    }
    if (is("runs1000")) {  // consecutive sorted blocks of 1000 elements
        for (std::size_t i = 0; i < n; i += 1000) std::sort(a + i, a + std::min(n, i + 1000));
        return;
    }
    std::sort(a, a + n);
    if (is("descending")) std::reverse(a, a + n);
    if (is("3swaps")) {
        for (int i = 0; i < 3; i++) std::swap(a[pos()], a[pos()]);
    }
    if (is("append10")) {
        for (std::size_t i = n - 10; i < n; i++) a[i] = value();
    }
    if (is("replace1pct")) {
        for (std::size_t i = 0; i < n / 100; i++) a[pos()] = value();
    }
}

double median(double* t, int reps) {
    std::sort(t, t + reps);
    return t[reps / 2];
}

}  // namespace

int main(int argc, char** argv) {
    const char* variant = argc > 1 ? argv[1] : "timsort";
    const int reps = argc > 2 ? std::atoi(argv[2]) : 7;
    if (reps < 1 || reps > 101) return 1;
    const bool baselines = std::strcmp(variant, "timsort") == 0;
    double times[101];

    std::cout << "algorithm,input,n,time_us,comparisons,swaps,buffer_moves,allocs,peak_aux_bytes\n";
    // Powers of 4 for every input, then n = 2112 * 4^k (random only) for the minrun experiment:
    // on powers of 2 the computed minrun is 32, so both minrun variants would do the same work.
    const std::size_t sizes[] = {1024, 4096, 16384, 65536, 262144, 1048576, 4194304,
                                 2112, 8448, 33792, 135168, 540672, 2162688};
    for (std::size_t n : sizes) {
        for (const char* kind : KINDS) {
            const bool minrun_size = (n & (n - 1)) != 0;
            if (minrun_size && std::strcmp(kind, "random") != 0) continue;
            SortBuffer input(n);
            generate(input.begin(), n, kind, 12345 + n);
            SortBuffer expected = input;
            std::sort(expected.begin(), expected.end());
            auto check = [&](SortBuffer& s) {
                if (!std::equal(s.begin(), s.end(), expected.begin())) {
                    std::cerr << "WRONG RESULT: " << kind << " " << n << "\n";
                    std::exit(1);
                }
            };

            heritage::SortMetrics m;
            for (int r = 0; r < reps; r++) {
                SortBuffer work = input;
                m.reset();
                sort(work, m);
                times[r] = m.elapsed_us;
                check(work);
            }
            std::cout << variant << ',' << kind << ',' << n << ',' << median(times, reps) << ','
                      << m.comparisons << ',' << m.element_swaps << ',' << m.buffer_moves << ','
                      << m.alloc_count << ',' << m.peak_aux_bytes << '\n';

            if (!baselines) continue;
            for (int stable = 0; stable < 2; stable++) {
                std::uint64_t count = 0;
                // Same counting overhead as in our sort.
                auto less = [&count](int x, int y) { count++; return x < y; };
                for (int r = 0; r < reps; r++) {
                    SortBuffer work = input;
                    count = 0;
                    double us = 0.0;
                    {
                        heritage::ScopedTimer timer(us);
                        if (stable) std::stable_sort(work.begin(), work.end(), less);
                        else std::sort(work.begin(), work.end(), less);
                    }
                    times[r] = us;
                    check(work);
                }
                // Only time and comparisons are measured for the library sorts.
                std::cout << (stable ? "std_stable_sort" : "std_sort") << ',' << kind << ',' << n << ','
                          << median(times, reps) << ',' << count << ",,,,\n";
            }
        }
    }
}
