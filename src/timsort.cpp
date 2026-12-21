#include <cassert>

#include "timsort.hpp"

// Constructor: get memory for n ints
SortBuffer::SortBuffer(std::size_t n) {
    data = new int[n];
    size = n;
}

// 1. Destructor: give the memory back
SortBuffer::~SortBuffer() {
    delete[] data;
}

// 2. Copy constructor: SortBuffer b = a;
SortBuffer::SortBuffer(const SortBuffer& other) {
    size = other.size;
    data = new int[size];
    for (std::size_t i = 0; i < size; i++) {
        data[i] = other.data[i];
    }
}

// 3. Copy assignment: b = a;
SortBuffer& SortBuffer::operator=(const SortBuffer& other) {
    if (this == &other) {
        return *this;
    }
    delete[] data;
    size = other.size;
    data = new int[size];
    for (std::size_t i = 0; i < size; i++) {
        data[i] = other.data[i];
    }
    return *this;
}

// 4. Move constructor: SortBuffer b = std::move(a);
SortBuffer::SortBuffer(SortBuffer&& other) {
    data = other.data;
    size = other.size;
    other.data = nullptr;
    other.size = 0;
}

// 5. Move assignment: b = std::move(a);
SortBuffer& SortBuffer::operator=(SortBuffer&& other) {
    if (this == &other) {
        return *this;
    }
    delete[] data;
    data = other.data;
    size = other.size;
    other.data = nullptr;
    other.size = 0;
    return *this;
}

// Minimum run length (listsort.txt, "Computing minrun").
// Keep halving n until it is below 64, if any halving dropped a 1 bit (n was odd), add 1 at the end. Result: n if n < 64, else 32..64.
std::size_t merge_compute_minrun(std::size_t n) {
    std::size_t r = 0;
    while (n >= 64) {
        if (n % 2 == 1) {
            r = 1;
        }
        n = n / 2;
    }
    return n + r;
}

// Binary insertion sort (listsort.txt, "Runs"; binarysort in listobject.c).
// [lo, start) is already sorted. Each element from start to hi is put in its
// place with a binary search. Equal elements go after the ones already there,
// so the sort is stable.
void binarysort(int* lo, int* hi, int* start, heritage::SortMetrics& m) {
    // if nothing is sorted, treat first element as sorted so start moves forward by one
    if (lo == start) {
        start++;
    }
    // visiting each unsorted element once inserting element at start into sorted part on its left
    for (; start < hi; start++) {
        int pivot = *start;
        // binary search: find the first place l where pivot < *l, the pivot lies between l and r
        int* l = lo;
        int* r = start;
        // keep searching until range still has more than one possible position, when l==r, only one position left
        while (l < r) {
            //finding middle element
            int* p = l + (r - l) / 2;
            m.comparisons++;
            //halving the range
            if (pivot < *p) {
                r = p;
            } else {
                l = p + 1;
            }
        }

        // shift [l, start) one place to the right, then put pivot at l
        for (int* p = start; p > l; p--) {
            *p = *(p - 1);
        }
        *l = pivot;
    }
}

// Length of the run that starts at lo (listsort.txt, "Runs").
// A run is ascending (a0 <= a1 <= ...) or strictly descending (a0 > a1 > ...).
// Strict, so that reversing it cannot swap two equal elements (stability).
// Sets descending to true if the run goes down.
std::size_t count_run(int* lo, int* hi, bool& descending, heritage::SortMetrics& m) {
    descending = false;
    lo++;
    // if second element passes the end the run starts at the last element and contains only that element
    // "a run is always at least 2 long, unless we start at the array's last element." (paper mention)
    if (lo == hi) {
        return 1;
    }
    // at least 2 elements
    std::size_t n = 2;
    m.comparisons++;
    // compare second element with first one
    if (*lo < *(lo - 1)) {
        // run goes down
        descending = true;
        // continue from third element up to end of the array
        for (lo = lo + 1; lo < hi; lo++) {
            m.comparisons++;
            if (*lo < *(lo - 1)) {
                n++;
            } else {
                break;
            }
        }
    }
    // if second element is not strictly smaller than the first one, run goes up
    else {
        for (lo = lo + 1; lo < hi; lo++) {
            m.comparisons++;
            // equal elements are allowed because ascending run is never reversed, so equal elements keep their order
            if (*lo < *(lo - 1)) {
                break;
            }
            n++;
        }
    }
    return n;
}

// Reverse [lo, hi) in place: swap the two ends and move towards the middle.
void reverse_slice(int* lo, int* hi, heritage::SortMetrics& m) {
    hi--;
    while (lo < hi) {
        int t = *lo;
        *lo = *hi;
        *hi = t;
        m.element_swaps++;
        lo++;
        hi--;
    }
}

// Maximum number of runs on the stack (listobject.c: MAX_MERGE_PENDING)
// merge_collapse keeps the stack so small that 85 is always enough
const int MAX_MERGE_PENDING = 85;

// One run on the stack: where it starts and how long it is (s_slice in listobject.c)
struct Run {
    int* base;
    std::size_t len;
};

// The run stack (MergeState in listobject.c): pending[0] is the oldest run,
// pending[n - 1] the newest one
struct MergeState {
    // plain array of 85 Runs
    Run pending[MAX_MERGE_PENDING];
    int n;
};

// Merge the two neighbouring sorted runs [pa, pa + na) and [pb, pb + nb) (listsort.txt, "Merge Memory").
// SIMPLE VERSION: copy run A to a temp array, then take the smaller front element each time, writing back into the array
// from the left. Galloping and the reuse of the temp array come later.
void merge_lo(int* pa, std::size_t na, int* pb, std::size_t nb, heritage::SortMetrics& m) {
    // copy A to a temp array (a raw heap array) because merged result is written back into the array starting at pa,
    // which is where A is. Without a copy, we would overwrite A's elements before reading them
    int* tmp = new int[na];
    m.alloc_count++;
    // largest temporary memory ever used in bytes
    if (na * sizeof(int) > m.peak_aux_bytes) {
        m.peak_aux_bytes = na * sizeof(int);
    }
    // copy A in the temp array
    for (std::size_t k = 0; k < na; k++) {
        tmp[k] = pa[k];
        m.buffer_moves++;
    }
    // where the next smallest element goes
    int* dest = pa;
    // front of A (in the temp array)
    int* a = tmp;
    int* a_end = tmp + na;
    // front of B (still in the array)
    int* b = pb;
    int* b_end = pb + nb;
    // go until both A and B have elements
    while (a < a_end && b < b_end) {
        m.comparisons++;
        // take from B only if strictly smaller so equal elements keep their order, stable
        if (*b < *a) {
            *dest = *b;
            b++;
        }

        else {
            *dest = *a;
            a++;
            // copy comes from the temp array so it counts as a buffer move
            m.buffer_moves++;
        }
        dest++;
    }

    // copy what is left of A, what is left of B is already in its place
    while (a < a_end) {
        *dest = *a;
        dest++;
        a++;
        m.buffer_moves++;
    }

    delete[] tmp;
}

// Merge the runs at stack positions i and i + 1 into one run at position i.
// i is always the second or third run from the top.
void merge_at(MergeState& ms, int i, heritage::SortMetrics& m) {
    // Read both runs start and length because the next lines change the stack
    int* pa = ms.pending[i].base;
    std::size_t na = ms.pending[i].len;
    int* pb = ms.pending[i + 1].base;
    std::size_t nb = ms.pending[i + 1].len;
    // the merged run starts where A starts and has both lengths
    ms.pending[i].len = na + nb;
    // i == n - 2: runs B and C were merged into one, so the top entry simply disappears, decreasing n handles that
    // i == n - 3: runs A and B were merged, but C (at i + 2) is still there, above the gap left at i + 1. Move C down one place to close the gap
    // if we merged the 3rd and 2nd from the top, the top run slides down one place
    if (i == ms.n - 3) {
        ms.pending[i + 1] = ms.pending[i + 2];
    }
    ms.n--;

    merge_lo(pa, na, pb, nb, m);
}

// Called after each push (listsort.txt, "The Merge Pattern"). With A, B, C
// the 3rd, 2nd and 1st run from the top, it keeps these two rules true:
//     1. A > B + C
//     2. B > C
// When a rule is broken, B is merged with the smaller of A and C
// (with C if they are equal), and the rules are checked again.
// This is Peters' 2002 version: it only looks at the top 3 runs.
void merge_collapse(MergeState& ms, heritage::SortMetrics& m) {
    Run* p = ms.pending;
    while (ms.n > 1) {
        // i = B, i - 1 = A, i + 1 = C
        int i = ms.n - 2;
        if (i > 0 && p[i - 1].len <= p[i].len + p[i + 1].len) {
            // rule 1 broken: merge B with the smaller of A and C
            if (p[i - 1].len < p[i + 1].len) {
                i--;
            }
            merge_at(ms, i, m);
        }
        else if (p[i].len <= p[i + 1].len) {
            // rule 2 broken: merge B and C
            merge_at(ms, i, m);
        }
        else {
            // both rules hold
            break;
        }
    }
}

// At the end: merge all runs left on the stack into one
// (again B with the smaller of A and C).
void merge_force_collapse(MergeState& ms, heritage::SortMetrics& m) {
    Run* p = ms.pending;
    while (ms.n > 1) {
        int i = ms.n - 2;
        if (i > 0 && p[i - 1].len < p[i + 1].len) {
            i--;
        }
        merge_at(ms, i, m);
    }
}

// The sort function from the course interface (listsort in listobject.c).
// Main loop: split the array into runs, from left to right. Each run is
// found with count_run, reversed if it goes down, and extended to minrun
// with binarysort if it is too short, then pushed on the run stack;
// merge_collapse merges runs on the stack when the rules are broken.
// At the end, merge_force_collapse merges what is left into one run.
void sort(SortBuffer& buf, heritage::SortMetrics& m) {
    heritage::ScopedTimer timer(m.elapsed_us);
    int* lo = buf.begin();
    int* hi = buf.end();
    //if 0 or 1 element, the array is already sorted
    if (hi - lo < 2) {
        return;
    }
    MergeState ms;
    ms.n = 0;
    std::size_t nremaining = hi - lo;
    std::size_t minrun = merge_compute_minrun(nremaining);
    do {
        // find the next run, and make it ascending
        bool descending;
        std::size_t n = count_run(lo, hi, descending, m);
        if (descending) {
            reverse_slice(lo, lo + n, m);
        }
        // if it is short, extend it to minrun elements (or to the end of the array)
        if (n < minrun) {
            std::size_t force = minrun;
            if (nremaining <= minrun) {
                force = nremaining;
            }
            binarysort(lo, lo + force, lo + n, m);
            n = force;
        }
        // push the run on the stack, then merge if the rules are broken
        assert(ms.n < MAX_MERGE_PENDING);
        ms.pending[ms.n].base = lo;
        ms.pending[ms.n].len = n;
        ms.n++;
        merge_collapse(ms, m);

        // move on to the rest of the array
        lo = lo + n;
        nremaining = nremaining - n;
    } while (nremaining > 0);
    // merge everything left on the stack into one sorted run
    merge_force_collapse(ms, m);
}
