#include <algorithm>
#include <cstdlib>
#include <iostream>

#include "timsort.hpp"

int main() {
    SortBuffer buf(5);
    int* p = buf.begin();
    p[0] = 5;
    p[1] = 3;
    p[2] = 8;
    p[3] = 1;
    p[4] = 9;

    heritage::SortMetrics m;
    sort(buf, m);

    // expected: 1 3 5 8 9
    for (int* q = buf.begin(); q != buf.end(); q++) {
        std::cout << *q << " ";
    }
    std::cout << "\n";

    // expected: 63 32 33 33
    std::cout << merge_compute_minrun(63) << " "
              << merge_compute_minrun(64) << " "
              << merge_compute_minrun(65) << " "
              << merge_compute_minrun(2112) << "\n";

    // random arrays of size 0..63: our sort must give the same result as std::sort
    std::srand(42);
    int failures = 0;
    for (int n = 0; n < 64; n++) {
        SortBuffer a(n);
        for (int* q = a.begin(); q != a.end(); q++) {
            *q = std::rand() % 100;
        }
        SortBuffer b = a;              // copy
        sort(a, m);
        std::sort(b.begin(), b.end());
        // We sort a with our code and b with the standard library. If our code is correct, they must end up identical
        for (int i = 0; i < n; i++) {
            if (a.begin()[i] != b.begin()[i]) {
                failures++;
                break;
            }
        }
    }
    std::cout << "random tests failed: " << failures << "\n";

    // Peters' counts for n = 50: sorted, strictly descending and all equal
    // input need n-1 = 49 comparisons; descending needs n/2 = 25 swaps.
    SortBuffer up(50);
    SortBuffer down(50);
    SortBuffer same(50);
    for (int i = 0; i < 50; i++) {
        // already sorted
        up.begin()[i] = i;
        // strictly descending
        down.begin()[i] = 50 - i;
        // all equal
        same.begin()[i] = 7;
    }
    // set all counters to 0
    m.reset();
    sort(up, m);
    // expected: 49 0
    std::cout << "sorted:     " << m.comparisons << " " << m.element_swaps << "\n";

    m.reset();
    sort(down, m);
    // expected: 49 25
    std::cout << "descending: " << m.comparisons << " " << m.element_swaps << "\n";

    m.reset();
    sort(same, m);
    // expected: 49 0
    std::cout << "all equal:  " << m.comparisons << " " << m.element_swaps << "\n";

    // the descending one must now be 1 2 3 ... 50
    int wrong = 0;
    for (int i = 0; i < 50; i++) {
        if (down.begin()[i] != i + 1) {
            wrong++;
        }
    }
    std::cout << "descending result wrong: " << wrong << "\n";

    // With merging, big arrays must now be fully sorted: compare with std::sort.
    int sizes[] = {64, 65, 100, 1000, 2112, 10000, 100000};
    int big_failures = 0;
    for (int s = 0; s < 7; s++) {
        int n = sizes[s];
        SortBuffer a(n);
        for (int* q = a.begin(); q != a.end(); q++) {
            *q = std::rand() % 1000;
        }
        SortBuffer b = a;
        sort(a, m);
        std::sort(b.begin(), b.end());
        for (int i = 0; i < n; i++) {
            if (a.begin()[i] != b.begin()[i]) {
                big_failures++;
                break;
            }
        }
    }
    // expected: 0
    std::cout << "big random tests failed: " << big_failures << "\n";

    // Sorted input of 100000: one single run, so n-1 comparisons and no merge,
    // which means no temp array at all.
    SortBuffer sorted(100000);
    for (int i = 0; i < 100000; i++) {
        sorted.begin()[i] = i;
    }
    m.reset();
    sort(sorted, m);
    // expected: 99999 0
    std::cout << "sorted 100000: " << m.comparisons << " " << m.alloc_count << "\n";

    return 0;
}
