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

### 3.3 Ambiguities in the source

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
Everything is compiled with `-Wall -Wextra -Werror` and `-fsanitize=address` (zero warnings,
no leaks).

## 6. Complexity analysis



## 7. Experimental evaluation



## 8. Legacy


