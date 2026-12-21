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
    //if nothing is sorted, treat first element as sorted so start moves forward by one
    if (lo == start) {
        start++;
    }
    //visiting each unsorted element once inserting element at start into sorted part on its left
    for (; start < hi; start++) {
        int pivot = *start;
        // binary search: find the first place l where pivot < *l, the pivot lies between l and r
        int* l = lo;
        int* r = start;
        //keep searching until range still has more than one possible position, when l==r, only one position left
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

// The sort function from the course interface.
// For now it sorts the whole array with binarysort; this is already what
// Timsort does when n < 64.
void sort(SortBuffer& buf, heritage::SortMetrics& m) {
    heritage::ScopedTimer timer(m.elapsed_us);
    int* lo = buf.begin();
    int* hi = buf.end();
    //if 0 or 1 element, the array is already sorted
    if (hi - lo < 2) {
        return;
    }
    binarysort(lo, hi, lo, m);
}
