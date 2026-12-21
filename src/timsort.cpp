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

// The sort function from the course interface (listsort in listobject.c).
// Main loop: split the array into runs, from left to right. Each run is
// found with count_run, reversed if it goes down, and extended to minrun
// with binarysort if it is too short.
// The run stack and merging are not written yet, so for now the array
// ends up as a sequence of sorted runs (fully sorted only when n < 64).
void sort(SortBuffer& buf, heritage::SortMetrics& m) {
    heritage::ScopedTimer timer(m.elapsed_us);
    int* lo = buf.begin();
    int* hi = buf.end();
    //if 0 or 1 element, the array is already sorted
    if (hi - lo < 2) {
        return;
    }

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

        // next step: push the run on the run stack, then merge_collapse

        // move on to the rest of the array
        lo = lo + n;
        nremaining = nremaining - n;
    } while (nremaining > 0);

    // next step: merge_force_collapse
}
