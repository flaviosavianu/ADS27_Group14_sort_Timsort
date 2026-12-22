#include <algorithm>
#include <climits>
#include <cstdlib>
#include <iostream>
#include <utility>

#include "timsort.hpp"

// how many checks failed so far
int failed = 0;

// count a failure if the condition is false
void check(bool ok) {
    if (!ok) {
        failed++;
    }
}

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
    check(p[0] == 1 && p[1] == 3 && p[2] == 5 && p[3] == 8 && p[4] == 9);

    // expected: 63 32 33 33
    std::cout << merge_compute_minrun(63) << " "
              << merge_compute_minrun(64) << " "
              << merge_compute_minrun(65) << " "
              << merge_compute_minrun(2112) << "\n";
    check(merge_compute_minrun(63) == 63 && merge_compute_minrun(64) == 32);
    check(merge_compute_minrun(65) == 33 && merge_compute_minrun(2112) == 33);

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
    check(failures == 0);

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
    check(m.comparisons == 49 && m.element_swaps == 0);

    m.reset();
    sort(down, m);
    // expected: 49 25
    std::cout << "descending: " << m.comparisons << " " << m.element_swaps << "\n";
    check(m.comparisons == 49 && m.element_swaps == 25);

    m.reset();
    sort(same, m);
    // expected: 49 0
    std::cout << "all equal:  " << m.comparisons << " " << m.element_swaps << "\n";
    check(m.comparisons == 49 && m.element_swaps == 0);

    // the descending one must now be 1 2 3 ... 50
    int wrong = 0;
    for (int i = 0; i < 50; i++) {
        if (down.begin()[i] != i + 1) {
            wrong++;
        }
    }
    std::cout << "descending result wrong: " << wrong << "\n";
    check(wrong == 0);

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
    check(big_failures == 0);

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
    m.reset();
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
    // B has at most 100 elements, so merge_hi needs at most 100 ints = 400 bytes of temp memory.
    // If merge_lo was used instead, it would copy the long run A and need much more.
    check(hi_wrong == 0 && m.peak_aux_bytes <= 400);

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
    check(m.peak_aux_bytes <= 50000 * sizeof(int));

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
    check(m.comparisons == 99999 && m.alloc_count == 0);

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
    check(blocks_wrong == 0 && m.alloc_count == 0);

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
    check(overlap_wrong == 0 && m.peak_aux_bytes == 996);

    // Galloping mode: two runs of 1000 made of blocks of 100.
    // A = 0..99, 200..299, ..., 1800..1899 and B = 100..199, 300..399, ..., 1900..1999.
    // The merge takes 100 from A, then 100 from B, and so on: long streaks, so galloping mode
    // copies each block with a few comparisons instead of one comparison per element.
    // Finding the two runs costs 1999 comparisons, the merge 272 more: 2271 in total.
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
    check(gal_wrong == 0 && m.comparisons == 2271);

    // Merge A with B: three runs of 100, 50 and 200 elements.
    // A = 0, 3, ..., 297   B = 1, 4, ..., 148   C = 0, 2, ..., 398
    // When C is pushed, A <= B + C breaks rule 1, and A is shorter than C,
    // so A and B are merged first and C moves down one place on the stack.
    // The biggest merge then copies 149 ints = 596 bytes. Merging B with C first would give a different size.
    SortBuffer abc(350);
    for (int i = 0; i < 100; i++) {
        abc.begin()[i] = 3 * i;
    }
    for (int i = 0; i < 50; i++) {
        abc.begin()[100 + i] = 3 * i + 1;
    }
    for (int i = 0; i < 200; i++) {
        abc.begin()[150 + i] = 2 * i;
    }
    SortBuffer abc_copy = abc;
    m.reset();
    sort(abc, m);
    std::sort(abc_copy.begin(), abc_copy.end());
    int abc_wrong = 0;
    for (int i = 0; i < 350; i++) {
        if (abc.begin()[i] != abc_copy.begin()[i]) {
            abc_wrong++;
        }
    }
    // expected: 0 596
    std::cout << "merge A with B: " << abc_wrong << " " << m.peak_aux_bytes << "\n";
    check(abc_wrong == 0 && m.peak_aux_bytes == 596);

    // Last run of one element: 0..99 is one run, then a single -1 is left alone at the end.
    // The result must be -1, 0, 1, ..., 99.
    SortBuffer single(101);
    for (int i = 0; i < 100; i++) {
        single.begin()[i] = i;
    }
    single.begin()[100] = -1;
    sort(single, m);
    int single_wrong = 0;
    for (int i = 0; i < 101; i++) {
        if (single.begin()[i] != i - 1) {
            single_wrong++;
        }
    }
    // expected: 0
    std::cout << "last run of one wrong: " << single_wrong << "\n";
    check(single_wrong == 0);

    // Negative numbers, and the smallest and largest int
    SortBuffer neg(1000);
    for (int* q = neg.begin(); q != neg.end(); q++) {
        *q = std::rand() % 2001 - 1000;
    }
    neg.begin()[0] = INT_MAX;
    neg.begin()[500] = INT_MIN;
    SortBuffer neg_copy = neg;
    sort(neg, m);
    std::sort(neg_copy.begin(), neg_copy.end());
    int neg_wrong = 0;
    for (int i = 0; i < 1000; i++) {
        if (neg.begin()[i] != neg_copy.begin()[i]) {
            neg_wrong++;
        }
    }
    // expected: 0
    std::cout << "negative numbers wrong: " << neg_wrong << "\n";
    check(neg_wrong == 0);

    // Rule of five
    SortBuffer x(2);
    x.begin()[0] = 10;
    x.begin()[1] = 20;
    // copy assignment: y gets its own copy, so changing x must not change y
    SortBuffer y(5);
    y = x;
    x.begin()[0] = 99;
    bool copy_ok = y.end() - y.begin() == 2 && y.begin()[0] == 10 && y.begin()[1] == 20;
    // move constructor: z takes the array of y, y is left empty
    int* old = y.begin();
    SortBuffer z = std::move(y);
    bool move_ok = z.begin() == old && z.end() - z.begin() == 2 && y.begin() == nullptr;
    // move assignment: w frees its own array and takes the one of z, z is left empty
    SortBuffer w(5);
    w = std::move(z);
    bool move_assign_ok = w.begin() == old && w.end() - w.begin() == 2 && z.begin() == nullptr;
    // expected: 1 1 1
    std::cout << "rule of five: " << copy_ok << " " << move_ok << " " << move_assign_ok << "\n";
    check(copy_ok && move_ok && move_assign_ok);

    // expected: 0
    std::cout << "failed checks: " << failed << "\n";
    // the program returns 1 if something failed, so a script (or ctest) can see it
    if (failed > 0) {
        return 1;
    }
    return 0;
}
