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

// Binary insertion sort (listsort.txt, "Runs", binarysort in listobject.c).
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
// merge_collapse keeps the stack so small that 85 is enough in practice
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
    // the temp array shared by all merges of one sort, and its size (made by merge_getmem, freed at the end of sort)
    int* a;
    std::size_t alloced;
    // how many wins in a row are needed to start galloping, starts at MIN_GALLOP and is
    // changed by merge_lo / merge_hi, kept here so it carries over from one merge to the next
    std::size_t min_gallop;
};

// Starting value of min_gallop, and the block length that keeps galloping mode going (MIN_GALLOP in listobject.c)
// Galloping costs more than a plain comparison when the block is short, and below about 7 it doesn't pay off
const std::size_t MIN_GALLOP = 7;

// Make sure the temp array has room for at least need elements (merge_getmem in listobject.c). If it is too small, throw it away and
// make a bigger one, the old content is not needed, so nothing is copied
void merge_getmem(MergeState& ms, std::size_t need, heritage::SortMetrics& m) {
    // if array we have is already big enough, do nothing
    if (need <= ms.alloced) {
        return;
    }
    delete[] ms.a;
    ms.a = new int[need];
    // new size
    ms.alloced = need;
    m.alloc_count++;
    // largest temporary memory ever used in bytes
    if (need * sizeof(int) > m.peak_aux_bytes) {
        m.peak_aux_bytes = need * sizeof(int);
    }
}

// Find where key belongs in the sorted array a[0..n-1] (listsort.txt, "Galloping", gallop_left in listobject.c).
// Returns k such that a[k-1] < key <= a[k]: the place before any elements equal to key.
// The search starts at position hint: first jump 1, 3, 7, 15, ... places away from hint until we pass key,
// then do a binary search in the last jump. If key is close to hint, this needs only a few comparisons.
std::size_t gallop_left(int key, int* a, std::size_t n, std::size_t hint, heritage::SortMetrics& m) {
    // last jump that did not pass the key
    std::size_t lastofs = 0;
    // jump about to be tried
    std::size_t ofs = 1;
    // key goes somewhere in [l, r], found by the jumps below
    std::size_t l;
    std::size_t r;
    m.comparisons++;
    // decide direction
    if (a[hint] < key) {
        // key is to the right of hint, jump right until a[hint + lastofs] < key <= a[hint + ofs]
        // biggest jump allowed
        std::size_t maxofs = n - hint;
        while (ofs < maxofs) {
            m.comparisons++;
            if (a[hint + ofs] < key) {
                lastofs = ofs;
                ofs = 2 * ofs + 1;
            } else {
                break;
            }
        }
        // if last jump passed the end, cut it back to maxofs
        if (ofs > maxofs) {
            ofs = maxofs;
        }
        // a[hint + lastofs] < key, so the answer is at least one place after it
        l = hint + lastofs + 1;
        // key <= a[hint + ofs], so the answer is at most hint + ofs
        r = hint + ofs;
    } else {
        // key <= a[hint], key is to the left of hint, jump left until a[hint - ofs] < key <= a[hint - lastofs]
        // furthest element is a[0] which is hint places away
        std::size_t maxofs = hint + 1;
        while (ofs < maxofs) {
            m.comparisons++;
            if (a[hint - ofs] < key) {
                break;
            }
            lastofs = ofs;
            ofs = 2 * ofs + 1;
        }
        // do not jump past the start of the array
        if (ofs > maxofs) {
            ofs = maxofs;
        }
        // a[hint - ofs] < key, so the answer is at least hint - ofs + 1
        l = hint + 1 - ofs;
        // key <= a[hint - lastofs], so the answer is at most hint - lastofs
        r = hint - lastofs;
    }
    // binary search in [l, r], find the first place where key <= a[r]
    while (l < r) {
        std::size_t mid = l + (r - l) / 2;
        m.comparisons++;
        if (a[mid] < key) {
            l = mid + 1;
        } else {
            r = mid;
        }
    }
    return r;
}

// Same as gallop_left, but returns k such that a[k-1] <= key < a[k]: the place after any elements equal to key (gallop_right in listobject.c).
// Having both keeps the merge stable, equal elements of A always stay before those of B.
std::size_t gallop_right(int key, int* a, std::size_t n, std::size_t hint, heritage::SortMetrics& m) {
    std::size_t lastofs = 0;
    std::size_t ofs = 1;
    std::size_t l;
    std::size_t r;
    m.comparisons++;
    if (key < a[hint]) {
        // key is to the left of hint, jump left until a[hint - ofs] <= key < a[hint - lastofs]
        std::size_t maxofs = hint + 1;
        while (ofs < maxofs) {
            m.comparisons++;
            if (key < a[hint - ofs]) {
                lastofs = ofs;
                ofs = 2 * ofs + 1;
            } else {
                break;
            }
        }
        if (ofs > maxofs) {
            ofs = maxofs;
        }
        l = hint + 1 - ofs;
        r = hint - lastofs;
    } else {
        // a[hint] <= key, key is to the right of hint, jump right until a[hint + lastofs] <= key < a[hint + ofs]
        std::size_t maxofs = n - hint;
        while (ofs < maxofs) {
            m.comparisons++;
            if (key < a[hint + ofs]) {
                break;
            }
            lastofs = ofs;
            ofs = 2 * ofs + 1;
        }
        if (ofs > maxofs) {
            ofs = maxofs;
        }
        l = hint + lastofs + 1;
        r = hint + ofs;
    }
    // binary search in [l, r], find the first place where key < a[r]
    while (l < r) {
        std::size_t mid = l + (r - l) / 2;
        m.comparisons++;
        if (key < a[mid]) {
            r = mid;
        } else {
            l = mid + 1;
        }
    }
    return r;
}

// Merge the two neighbouring sorted runs [pa, pa + na) and [pb, pb + nb) (listsort.txt, "Merge Memory").
// Used when A is not longer than B. Copy run A to the temp array, then take the smaller front element each time,
// writing back into the array from the left.
// Two modes (listsort.txt, "Galloping"): "one pair at a time" until one run wins min_gallop times in a row,
// then galloping mode, which copies whole blocks found with gallop_right / gallop_left, until both blocks are shorter than MIN_GALLOP.
// Because of the trimming in merge_at we know: B[0] < A[0], and A's last element is bigger than everything in B.
void merge_lo(MergeState& ms, int* pa, std::size_t na, int* pb, std::size_t nb, heritage::SortMetrics& m) {
    // copy A to the temp array because merged result is written back into the array starting at pa,
    // which is where A is. Without a copy, we would overwrite A's elements before reading them
    merge_getmem(ms, na, m);
    int* tmp = ms.a;
    // copy A in the temp array
    for (std::size_t k = 0; k < na; k++) {
        tmp[k] = pa[k];
        m.buffer_moves++;
    }
    // where the next smallest element goes
    int* dest = pa;
    // pa is the front of A in the temp array
    // pb is the front of B (still in the array)
    pa = tmp;
    // acount / bcount = how many times in a row A / B won (in galloping mode: length of the last block copied)
    std::size_t acount;
    std::size_t bcount;
    // k = length of a block found by galloping
    std::size_t k;

    // B[0] < A[0] (trimming in merge_at), so B[0] is the first element of the result
    *dest = *pb;
    dest++;
    pb++;
    nb--;
    if (nb == 0) {
        goto Succeed;
    }
    // only A's last element is left, and it is bigger than all of B (trimming in merge_at)
    if (na == 1) {
        goto CopyB;
    }

    while (true) {
        acount = 0;
        bcount = 0;
        // "one pair at a time" mode, until one run wins min_gallop times in a row
        while (true) {
            m.comparisons++;
            // take from B only if strictly smaller so equal elements keep their order, stable
            if (*pb < *pa) {
                *dest = *pb;
                dest++;
                pb++;
                nb--;
                bcount++;
                acount = 0;
                if (nb == 0) {
                    goto Succeed;
                }
                if (bcount >= ms.min_gallop) {
                    break;
                }
            } else {
                *dest = *pa;
                dest++;
                pa++;
                na--;
                // copy comes from the temp array so it counts as a buffer move
                m.buffer_moves++;
                acount++;
                bcount = 0;
                if (na == 1) {
                    goto CopyB;
                }
                if (acount >= ms.min_gallop) {
                    break;
                }
            }
        }

        // galloping mode: one run is winning a lot, so search for whole blocks instead of one element at a time.
        // +1 here and -1 at the start of the first step below cancel out, so the first step leaves min_gallop as it was
        // Only the second, third,... steps really lower min_gallop. If galloping stops after one step, min_gallop hasn't changed
        ms.min_gallop++;
        do {
            // every step in galloping mode makes it easier to start galloping again (never below 1)
            if (ms.min_gallop > 1) {
                ms.min_gallop--;
            }
            // how many elements of A are <= B[0]? They all come before B[0]
            k = gallop_right(*pb, pa, na, 0, m);
            acount = k;
            // copy those k elements from tmp to the output and move the pointers forward by k
            for (std::size_t j = 0; j < k; j++) {
                dest[j] = pa[j];
                m.buffer_moves++;
            }
            dest = dest + k;
            pa = pa + k;
            na = na - k;
            if (na == 1) {
                goto CopyB;
            }
            // can't happen (A's last element is bigger than all of B), kept like Peters (safety guard)
            if (na == 0) {
                goto Succeed;
            }
            // now B[0] is the smallest, move it
            *dest = *pb;
            dest++;
            pb++;
            nb--;
            if (nb == 0) {
                goto Succeed;
            }

            // how many elements of B are < A[0]? They all come before A[0], move them in one go
            k = gallop_left(*pa, pb, nb, 0, m);
            bcount = k;
            // B moves inside the array, to the left (dest is behind pb), so copying from the left is safe
            for (std::size_t j = 0; j < k; j++) {
                dest[j] = pb[j];
            }
            dest = dest + k;
            pb = pb + k;
            nb = nb - k;
            if (nb == 0) {
                goto Succeed;
            }
            // now A[0] is the smallest, move it
            *dest = *pa;
            dest++;
            pa++;
            na--;
            m.buffer_moves++;
            if (na == 1) {
                goto CopyB;
            }
            // keep galloping while at least one of the two blocks was long
        } while (acount >= MIN_GALLOP || bcount >= MIN_GALLOP);
        // galloping did not pay off: going back to "one pair at a time", and make it harder to start galloping again
        ms.min_gallop++;
    }

Succeed:
    // B is finished: copy what is left of A (what is left of B, if anything, is already in its place)
    for (std::size_t j = 0; j < na; j++) {
        dest[j] = pa[j];
        m.buffer_moves++;
    }
    return;

CopyB:
    // only A's last element is left, and it is bigger than everything left in B (trimming in merge_at):
    // move the rest of B to the left, then put A's last element at the end
    for (std::size_t j = 0; j < nb; j++) {
        dest[j] = pb[j];
    }
    dest[nb] = *pa;
    m.buffer_moves++;
}

// The mirror image of merge_lo, used when B is shorter than A (listsort.txt, "Merge Memory").
// Copy run B to the temp array, then take the larger back element each time, writing into the array from the right end.
// Positions are counted from pa: A is pa[0..na-1], B was pa[na..na+nb-1]
// Same two modes as merge_lo, but from the right. Because of the trimming in merge_at we know:
// A's last element is bigger than all of B, and B[0] is smaller than everything in A.
void merge_hi(MergeState& ms, int* pa, std::size_t na, int* pb, std::size_t nb, heritage::SortMetrics& m) {
    // copy B to the temp array
    merge_getmem(ms, nb, m);
    int* tmp = ms.a;
    for (std::size_t k = 0; k < nb; k++) {
        tmp[k] = pb[k];
        m.buffer_moves++;
    }
    // the free slots are at the right end (where B was). So we fill the result from the right end, placing the largest element first,
    // then the next largest, and so on
    // na and nb = how many elements of A and B are not merged yet
    // the last of them are pa[na - 1] (A, in the array) and tmp[nb - 1] (B, in the temp array),
    // and the next free place (from the right) is pa[na + nb - 1]
    std::size_t acount;
    std::size_t bcount;
    std::size_t k;

    // A's last element is bigger than all of B (trimming), so it is the last element of the result
    pa[na + nb - 1] = pa[na - 1];
    na--;
    if (na == 0) {
        goto Succeed;
    }
    // only B[0] is left, and it is smaller than all of A
    if (nb == 1) {
        goto CopyA;
    }

    while (true) {
        acount = 0;
        bcount = 0;
        // "one pair at a time" mode, comparing the two largest remaining elements
        while (true) {
            m.comparisons++;
            // take from A only if B is strictly smaller: on equal elements B's goes
            // to the right, so equal elements keep their order (stable)
            if (tmp[nb - 1] < pa[na - 1]) {
                pa[na + nb - 1] = pa[na - 1];
                na--;
                acount++;
                bcount = 0;
                if (na == 0) {
                    goto Succeed;
                }
                if (acount >= ms.min_gallop) {
                    break;
                }
            } else {
                pa[na + nb - 1] = tmp[nb - 1];
                nb--;
                // copy comes from the temp array so it counts as a buffer move
                m.buffer_moves++;
                bcount++;
                acount = 0;
                if (nb == 1) {
                    goto CopyA;
                }
                if (bcount >= ms.min_gallop) {
                    break;
                }
            }
        }

        // galloping mode, as in merge_lo but searching from the right end (hint = last position)
        ms.min_gallop++;
        do {
            if (ms.min_gallop > 1) {
                ms.min_gallop--;
            }
            // elements of A from position k on are > B's last element: they all go after it, move them in one go
            k = gallop_right(tmp[nb - 1], pa, na, na - 1, m);
            acount = na - k;
            // A moves inside the array, to the right, so copy starting from the right end (like merge_hi itself)
            for (std::size_t j = 0; j < acount; j++) {
                pa[na + nb - 1 - j] = pa[na - 1 - j];
            }
            na = k;
            if (na == 0) {
                goto Succeed;
            }
            // now B's last element is the largest, move it
            pa[na + nb - 1] = tmp[nb - 1];
            nb--;
            m.buffer_moves++;
            if (nb == 1) {
                goto CopyA;
            }

            // elements of B from position k on are >= A's last element: they all go after it, copy them in one go
            k = gallop_left(pa[na - 1], tmp, nb, nb - 1, m);
            bcount = nb - k;
            for (std::size_t j = 0; j < bcount; j++) {
                pa[na + k + j] = tmp[k + j];
                m.buffer_moves++;
            }
            nb = k;
            if (nb == 1) {
                goto CopyA;
            }
            // can't happen (B[0] is smaller than all of A), kept like Peters
            if (nb == 0) {
                goto Succeed;
            }
            // now A's last element is the largest, move it
            pa[na + nb - 1] = pa[na - 1];
            na--;
            if (na == 0) {
                goto Succeed;
            }
        } while (acount >= MIN_GALLOP || bcount >= MIN_GALLOP);
        ms.min_gallop++;
    }

Succeed:
    // A is finished: copy what is left of B to the front (what is left of A, if anything, is already in its place)
    for (std::size_t j = 0; j < nb; j++) {
        pa[j] = tmp[j];
        m.buffer_moves++;
    }
    return;

CopyA:
    // only B[0] is left, and it is smaller than everything left in A:
    // move the rest of A one place to the right (from the right end), then put B[0] at the front
    for (std::size_t j = na; j > 0; j--) {
        pa[j] = pa[j - 1];
    }
    pa[0] = tmp[0];
    m.buffer_moves++;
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

    // Trimming (listsort.txt, "Merge Memory"): elements already in their final place are not merged.
    // Everything in A before position k is ≤ B[0]. Those elements are smaller than everything in B, so they're already in their final place.
    std::size_t k = gallop_right(*pb, pa, na, 0, m);
    pa = pa + k;
    na = na - k;
    // all of A is <= B[0], the two runs are already in order, nothing to merge
    if (na == 0) {
        return;
    }
    // Where does A's last element go in B? Everything in B after that place is >= it, so it is already in place.
    // The search starts from the end of B (hint nb - 1), because that is where the answer is likely to be
    nb = gallop_left(pa[na - 1], pb, nb, nb - 1, m);
    if (nb == 0) {
        return;
    }

    // copy the shorter run to the temp array, so it never needs more than n/2 elements
    if (na <= nb) {
        merge_lo(ms, pa, na, pb, nb, m);
    } else {
        merge_hi(ms, pa, na, pb, nb, m);
    }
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
// with binarysort if it is too short, then pushed on the run stack,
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
    ms.a = nullptr;
    ms.alloced = 0;
    ms.min_gallop = MIN_GALLOP;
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
    // give the temp array back (merge_freemem in listobject.c)
    delete[] ms.a;
}
