# Timsort: an Algorithmic Heritage report

ADS 2026-27, Group 14. Members: (names, surnames, student IDs)

Notation: **[PAPER]** marks what comes from Tim Peters' sources, **[OURS]** marks our own decisions.

## 1. Sources and bibliography



## 2. Historical context



## 3. Reconstruction

### 3.1 Primary sources used

- T. Peters, `listsort.txt`, design note for the CPython list sort, 2002. We use the version
  shipped with Python 2.3.7: https://github.com/python/cpython/blob/v2.3.7/Objects/listsort.txt
- T. Peters, `Objects/listobject.c`, CPython 2.3.7, the original C implementation:
  https://github.com/python/cpython/blob/v2.3.7/Objects/listobject.c

The design note explains *why* each choice was made. The C code shows the exact details. Our
function names follow the ones in `listobject.c`, so each part can be compared with the original.

### 3.2 Computing minrun

**Idea [PAPER].** Timsort splits the array into runs. Runs shorter than *minrun* are extended
with binary insertion sort until they have minrun elements. Peters picks minrun so that:

- if N < 64, minrun = N (the whole array is sorted by insertion sort);
- otherwise minrun is between 32 and 64, chosen so that N / minrun is a power of 2, or close to
  but strictly less than a power of 2. Then the merges at the end are balanced.

His example: for N = 2112, minrun = 32 gives 66 runs, and the last merge combines 2048 elements
with only 64, which wastes work. With minrun = 33 we get 64 runs and all merges are balanced.

The rule in `listsort.txt`: "take the first 6 bits of N, and add 1 if any of the remaining bits
are set."

**Pseudocode.**

```
MERGE-COMPUTE-MINRUN(n)
    r = 0                      // becomes 1 if a 1 bit is dropped
    while n >= 64
        if n is odd
            r = 1
        n = floor(n / 2)
    return n + r
```

Examples: 63 -> 63, 64 -> 32, 65 -> 33, 2112 -> 33.

**Differences from the original code [OURS].** The behaviour is identical. Only the way it is
written changes:

| Original (`listobject.c`, 2.3.7) | Ours | Why |
|---|---|---|
| `int n`, returns `int` | `std::size_t` | the standard C++ type for sizes; matches `SortBuffer`; avoids signed/unsigned warnings, which `-Werror` turns into errors |
| `r \|= n & 1;` | `if (n % 2 == 1) r = 1;` | same result, easier to read |
| `n >>= 1;` | `n = n / 2;` | same result, easier to read |
| `assert(n >= 0);` | removed | `std::size_t` can never be negative |

### 3.3 Binary insertion sort

**Idea [PAPER].** Short runs are extended to minrun elements with binary insertion sort, and
when N < 64 the whole array is sorted this way. For each new element (the *pivot*), a binary
search finds its place in the sorted part on its left; the larger elements shift one place right
and the pivot goes into the gap. If there are elements equal to the pivot, the search stops
*after* them, which is why the sort is stable. Binary search keeps comparisons low (about
log2(k) per element), which matters in Python where a comparison is expensive; the shifting is
cheap because it is just moving memory.

**Pseudocode.** `[lo, start)` is already sorted; `[start, hi)` is not.

```
BINARYSORT(lo, hi, start)
    if start == lo
        start = start + 1
    for each position s from start to hi - 1
        pivot = A[s]
        l = lo, r = s
        while l < r                    // pivot >= all of A[lo..l-1], pivot < all of A[r..s-1]
            p = l + floor((r - l) / 2)
            if pivot < A[p]
                r = p
            else
                l = p + 1
        shift A[l..s-1] one place to the right
        A[l] = pivot
```

**Differences from the original code [OURS].** The logic is the same.

| Original (`listobject.c`, 2.3.7) | Ours | Why |
|---|---|---|
| `PyObject **` pointers, Python comparison | `int*` pointers, `<` on ints | the course interface sorts `int` |
| `do { ... } while (l < r);` | `while (l < r) { ... }` | the same here, because l < r is always true at the start |
| `(r - l) >> 1` | `(r - l) / 2` | same result, easier to read |
| returns `-1` if a comparison fails (Python exception) | returns nothing | comparing two ints cannot fail |
| no counters | `m.comparisons++` before each `<` | the course metrics |

**The course `sort` function [OURS].** `sort(SortBuffer&, SortMetrics&)` returns at once when
there are fewer than 2 elements (like `listsort` in the original), otherwise it currently calls
`binarysort` on the whole array. The full run detection and merging will replace this in the next
steps. The running time goes into `m.elapsed_us` with the course's `heritage::ScopedTimer`.

### 3.4 Ambiguities in the source

(to be filled in as we reconstruct the other parts)

## 4. Implementation

### 4.1 SortBuffer [OURS, following the course interface]

The course interface asks for a class `SortBuffer` with a raw pointer `int* data`, a
`size_t size`, an explicit constructor, a destructor and `begin()` / `end()`. Our class:

- the constructor allocates `new int[n]`, the destructor releases it with `delete[]`;
- `begin()` returns `data`, `end()` returns `data + size` (pointer arithmetic);
- it also follows the **rule of five**: copy constructor and copy assignment make a deep copy
  (a new array, element by element), while move constructor and move assignment take over the
  pointer and leave the source empty (`nullptr`, size 0). The slides require the rule of five
  only for `LimbBuffer`; we apply it here too, so that copying a `SortBuffer` can never cause
  two objects to delete the same memory.

## 5. Testing

(in progress) `tests/test.cpp` currently checks that a `SortBuffer` can be filled and read
back, and prints `merge_compute_minrun` for 63, 64, 65 and 2112 (expected 63 32 33 33).
`sort` is checked against `std::sort` (the trusted reference) on random arrays of every size
from 0 to 63.
Everything is compiled with `-Wall -Wextra -Werror` and `-fsanitize=address` (zero warnings,
no leaks).

## 6. Complexity analysis



## 7. Experimental evaluation



## 8. Legacy


