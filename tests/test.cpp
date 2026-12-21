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
    // input need n-1 = 49 comparisons, descending needs n/2 = 25 swaps.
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

    // merge_hi: 900 sorted elements followed by 100 random ones. The long run
    // of 900 is on the left and the short runs on the right, so B is shorter
    // than A and merge_hi is used. The result must equal std::sort.
    SortBuffer hi_test(1000);
    for (int i = 0; i < 1000; i++) {
        if (i < 900) {
            hi_test.begin()[i] = i;
        } else {
            hi_test.begin()[i] = std::rand() % 1000;
        }
    }
    SortBuffer hi_copy = hi_test;
    sort(hi_test, m);
    std::sort(hi_copy.begin(), hi_copy.end());
    int hi_wrong = 0;
    for (int i = 0; i < 1000; i++) {
        if (hi_test.begin()[i] != hi_copy.begin()[i]) {
            hi_wrong++;
        }
    }
    // expected: 0
    std::cout << "merge_hi test wrong: " << hi_wrong << "\n";

    // Temp memory on 100000 random elements: the shorter run is copied, so the
    // temp array never needs more than n/2 = 50000 ints (200000 bytes), and it
    // is reused, so only a few allocations happen.
    SortBuffer rnd(100000);
    for (int* q = rnd.begin(); q != rnd.end(); q++) {
        *q = std::rand();
    }
    m.reset();
    sort(rnd, m);
    // expected: 1 (yes, at most n/2), then a small number of allocations
    std::cout << "peak temp <= n/2: " << (m.peak_aux_bytes <= 50000 * sizeof(int))
              << ", allocations: " << m.alloc_count << "\n";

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

    // Trimming, case 1: 128 elements = 4 blocks of 32 (minrun of 128 is 32).
    // Each block is 0..31, 32..63, ... with its first two elements swapped,
    // so count_run finds a run of 2 and binarysort extends it to the whole block.
    // The 4 runs are already in order: trimming sees that and skips every merge, so no temp array.
    SortBuffer blocks(128);
    for (int i = 0; i < 128; i++) {
        blocks.begin()[i] = i;
    }
    for (int i = 0; i < 128; i = i + 32) {
        blocks.begin()[i] = i + 1;
        blocks.begin()[i + 1] = i;
    }
    m.reset();
    sort(blocks, m);
    int blocks_wrong = 0;
    for (int i = 0; i < 128; i++) {
        if (blocks.begin()[i] != i) {
            blocks_wrong++;
        }
    }
    // expected: 0 0
    std::cout << "trim blocks: " << blocks_wrong << " " << m.alloc_count << "\n";

    // Trimming, case 2: 0..499 followed by 250..749 (two runs of 500).
    // 0..249 of A are <= B[0] = 250, and 500..749 of B are >= A's last = 499,
    // so only 250..499 (A) and 250..498 (B) are merged: temp array of 249 ints, not 500.
    SortBuffer overlap(1000);
    for (int i = 0; i < 500; i++) {
        overlap.begin()[i] = i;
        overlap.begin()[500 + i] = 250 + i;
    }
    SortBuffer overlap_copy = overlap;
    m.reset();
    sort(overlap, m);
    std::sort(overlap_copy.begin(), overlap_copy.end());
    int overlap_wrong = 0;
    for (int i = 0; i < 1000; i++) {
        if (overlap.begin()[i] != overlap_copy.begin()[i]) {
            overlap_wrong++;
        }
    }
    // expected: 0 996 (249 ints * 4 bytes)
    std::cout << "trim overlap: " << overlap_wrong << " " << m.peak_aux_bytes << "\n";

    // Galloping mode: two runs of 1000 made of blocks of 100.
    // A = 0..99, 200..299, ..., 1800..1899 and B = 100..199, 300..399, ..., 1900..1999.
    // The merge takes 100 from A, then 100 from B, and so on: long streaks, so galloping mode
    // copies each block with a few comparisons instead of one comparison per element.
    // Finding the two runs costs 1999 comparisons, the merge 272 more: 2271 in total.
    // Without galloping mode (only "one pair at a time") the total is 3726.
    SortBuffer gal(2000);
    for (int i = 0; i < 1000; i++) {
        gal.begin()[i] = (i / 100) * 200 + i % 100;
        gal.begin()[1000 + i] = (i / 100) * 200 + 100 + i % 100;
    }
    m.reset();
    sort(gal, m);
    int gal_wrong = 0;
    for (int i = 0; i < 2000; i++) {
        if (gal.begin()[i] != i) {
            gal_wrong++;
        }
    }
    // expected: 0 2271
    std::cout << "gallop blocks: " << gal_wrong << " " << m.comparisons << "\n";

    return 0;
}
