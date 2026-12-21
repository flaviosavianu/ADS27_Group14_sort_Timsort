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

### 3.4 Runs: count_run and reverse_slice

**Idea [PAPER].** Timsort looks for order that is already in the data. `count_run` returns the
length of the run that starts at the current position. In Peters' words (`listsort.txt`,
"Runs"), a run is either "ascending", which means non-decreasing (`a0 <= a1 <= a2 <= ...`), or
"descending", which means strictly decreasing (`a0 > a1 > a2 > ...`). A run is at least 2 long,
unless it starts at the last element.

A descending run is reversed in place with `reverse_slice` ("swap elements starting at each end,
and converge at the middle"). This is why descending must be *strict*: reversing a slice that
contains equal elements would change their order and break stability. With the strict
definition, a descending run has no equal elements.

**Pseudocode.**

```
COUNT-RUN(lo, hi)                      // returns (n, descending)
    descending = false
    if lo + 1 == hi
        return (1, false)
    n = 2
    if A[lo+1] < A[lo]                 // going down
        descending = true
        for i = lo + 2 to hi - 1
            if A[i] < A[i-1]
                n = n + 1
            else
                break
    else                               // going up (or equal)
        for i = lo + 2 to hi - 1
            if A[i] < A[i-1]
                break
            n = n + 1
    return (n, descending)

REVERSE-SLICE(lo, hi)                  // reverses A[lo..hi-1]
    hi = hi - 1
    while lo < hi
        swap A[lo] and A[hi]
        lo = lo + 1
        hi = hi - 1
```

Only `<` is used: "not (A[i] < A[i-1])" means A[i] >= A[i-1], which is the ascending test.

**Differences from the original code [OURS].**

| Original (`listobject.c`, 2.3.7) | Ours | Why |
|---|---|---|
| `int *descending` (output through a pointer, 0 or 1) | `bool& descending` | a reference and a `bool` are the plain C++ way to return a yes/no value |
| returns `int`, `-1` if a comparison fails | returns `std::size_t`, cannot fail | comparing two ints cannot fail |
| `IFLT(...) ; else break;` (macro with an empty branch) | normal `if / else` | easier to read |
| no counters | `m.comparisons` for each `<`, `m.element_swaps` for each swap | the course metrics |

On input that is already sorted, strictly descending, or all equal, the whole array is one
run: this costs exactly N - 1 comparisons, the same numbers Peters reports, and a descending
input also costs floor(N/2) swaps.

### 3.5 The main loop

**Idea [PAPER].** The array is processed from left to right, one run at a time. Each natural run
is found with `count_run` and reversed if it is descending. If it is shorter than minrun, it is
"artificially boosted" to minrun elements with binary insertion sort (`listsort.txt`, "Runs"),
except at the end of the array, where the last run simply takes all the elements that are left.
The run is then pushed on the run stack and `merge_collapse` is called. When the whole array has
been split into runs, `merge_force_collapse` merges all runs still on the stack into one.

In random data natural runs are very short, so almost every run is boosted to exactly minrun
elements; this is what makes the merges balanced. Long natural runs are kept as they are, which
is where Timsort gains on partly sorted data.

**Pseudocode.**

```
TIMSORT(A[lo..hi-1])
    if hi - lo < 2
        return                              // 0 or 1 element: already sorted
    stack = empty
    nremaining = hi - lo
    minrun = MERGE-COMPUTE-MINRUN(nremaining)
    repeat
        (n, descending) = COUNT-RUN(lo, hi)
        if descending
            REVERSE-SLICE(lo, lo + n)
        if n < minrun
            force = min(minrun, nremaining)
            BINARYSORT(lo, lo + force, lo + n)    // the first n are already sorted
            n = force
        push (lo, n) on stack
        MERGE-COLLAPSE(stack)
        lo = lo + n
        nremaining = nremaining - n
    until nremaining == 0
    MERGE-FORCE-COLLAPSE(stack)
```

**Differences from the original code [OURS].**

| Original (`listsort` in `listobject.c`, 2.3.7) | Ours | Why |
|---|---|---|
| sorts a Python list; handles `key`/`reverse` arguments and errors (`goto fail`) | sorts the `int` array of a `SortBuffer` | the course interface |
| `force = nremaining <= minrun ? nremaining : minrun` | the same with a plain `if` | easier to read |
| run stack and temp memory together in `MergeState` | `MergeState` holds only the stack for now; the temp array is made in each merge | simpler for now (see 3.7) |
| no counters, no timing | `heritage::ScopedTimer` adds the time to `m.elapsed_us` | the course metrics |

### 3.6 The run stack and the merge pattern

**Idea [PAPER].** Because of stability, only two *consecutive* runs may be merged: with runs
A, B, C, merging A with C first could move an element of A past an equal element of B
(`listsort.txt`, "The Merge Pattern"). So the runs not merged yet are kept on a stack, in the
same order as in the array, each as (start, length).

Peters wants to delay merging, to see what patterns come later, but also to merge soon, while the
new run is still in the cache, and the stack has a fixed size. His compromise keeps two rules
("invariants") on the lengths A, B, C of the three runs on top of the stack (C on top):

1. A > B + C
2. B > C

If rule 1 is broken, B is merged with the smaller of A and C ("ties favor C, for the
freshness-in-cache reason"); if only rule 2 is broken, B is merged with C. This repeats until
both rules hold. Rule 2 makes the lengths decrease towards the top; rule 1 makes them grow at
least like the Fibonacci numbers from top to bottom, so the stack has at most about
log_phi(N) entries (phi = 1.618...), and 85 slots are enough. On random data all runs have
length minrun, and the rules produce perfectly balanced merges (33+33, 66+66, 132+132, ... for
N = 2112).

**Pseudocode.** `p[0..n-1]` is the stack, `p[n-1]` the top.

```
MERGE-COLLAPSE(p)
    while n > 1
        i = n - 2                                   // B = p[i], A = p[i-1], C = p[i+1]
        if i > 0 and p[i-1].len <= p[i].len + p[i+1].len    // rule 1 broken
            if p[i-1].len < p[i+1].len
                i = i - 1                           // A is smaller: merge A and B
            MERGE-AT(p, i)
        else if p[i].len <= p[i+1].len              // rule 2 broken
            MERGE-AT(p, i)                          // merge B and C
        else
            break                                   // both rules hold

MERGE-FORCE-COLLAPSE(p)
    while n > 1
        i = n - 2
        if i > 0 and p[i-1].len < p[i+1].len
            i = i - 1
        MERGE-AT(p, i)

MERGE-AT(p, i)                                      // merges p[i] and p[i+1]
    (pa, na) = p[i];  (pb, nb) = p[i+1]
    p[i].len = na + nb
    if i == n - 3                                   // merged A and B: C moves down
        p[i+1] = p[i+2]
    n = n - 1
    MERGE(pa, na, pb, nb)
```

**Differences from the original code [OURS].**

| Original (`listobject.c`, 2.3.7) | Ours | Why |
|---|---|---|
| `struct s_slice { PyObject **base; int len; }` | `struct Run { int* base; std::size_t len; }` | ints, and `size_t` for lengths |
| loop variable called `n`, next to `ms->n` | called `i` | two different things called `n` were confusing |
| `merge_at` first trims A and B with `gallop_right` / `gallop_left`, then calls `merge_lo` if na <= nb, else `merge_hi` | no trimming yet; always the simple merge of 3.7 | written step by step; trimming and `merge_hi` come next |
| functions return `-1` on a comparison error | `void` | int comparisons cannot fail |
| we keep Peters' 2002 rule (only the top 3 runs are checked) | the same | faithful to the source; see 3.8 for the 2015 bug |

### 3.7 Merging two runs (simple version, for now)

**Idea [PAPER].** Merging two neighbouring runs in place without extra memory is "very
difficult", but with temp memory for min(A, B) elements it is easy (`listsort.txt`, "Merge
Memory"). If A is the smaller one (`merge_lo`), copy A to a temp array, then do the usual merge
from left to right, writing into the place where A was. There is always a free slot to write to,
because the number of free slots equals the number of elements still in the temp array. When B
runs out first, the rest of the temp array is copied back; when A runs out first, the rest of B
is already in place.

**Pseudocode (our current version).**

```
MERGE-LO(pa, na, pb, nb)
    tmp = new array of na elements
    copy A[pa..pa+na-1] into tmp
    dest = pa, a = 0, b = pb
    while a < na and b < pb + nb
        if A[b] < tmp[a]              // take from B only if strictly smaller: stable
            A[dest] = A[b];  b = b + 1
        else
            A[dest] = tmp[a];  a = a + 1
        dest = dest + 1
    copy the rest of tmp to A[dest..]  // the rest of B is already in place
    delete tmp
```

**Differences from the original code [OURS].** For now this is a deliberately simplified
`merge_lo`; it sorts correctly, but it does not yet do what Peters does for speed and memory:

| Original (`listobject.c`, 2.3.7) | Ours (for now) |
|---|---|
| copies the *shorter* run: `merge_lo` if A is shorter, `merge_hi` (right to left) if B is | always copies A, left to right |
| one temp array kept in `MergeState` and only grown when needed (`merge_getmem`), freed at the end | a new temp array for every merge, freed at once |
| "one pair at a time" mode, switching to galloping mode after `min_gallop` wins in a row | only "one pair at a time" |
| elements moved with `memcpy` / `memmove` | plain loops |

Counted metrics: each `<` in `m.comparisons`; each copy into or out of the temp array in
`m.buffer_moves`; each temp array in `m.alloc_count`; the largest one, in bytes, in
`m.peak_aux_bytes`.

### 3.8 Ambiguities in the source

1. **"By induction" and the 2015 bug.** `listsort.txt` says that the two rules hold for the
   whole stack, so the stack stays small, but `merge_collapse` only checks the three runs on top.
   De Gouw et al. (CAV 2015, "OpenJDK's java.utils.Collection.sort() is broken") showed that
   after a merge a rule can become false further down the stack, so the claim is not true in
   general. The sort still gives correct output; only the bound on the stack size is affected.
   CPython's 85 slots were still enough for any array that fits in memory, but Java's smaller
   stack could overflow. We implement the 2002 rule, as in the source. (to be expanded)
2. **Error handling.** The original must stop cleanly if a Python comparison raises an exception,
   and has code for it in every function. With `int` keys a comparison cannot fail, so we leave
   this code out.

(more to be added with merge_hi, trimming and galloping)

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
from 0 to 63, and of sizes 64, 65, 100, 1000, 2112, 10000 and 100000 (these need merging). For N = 50, sorted, strictly descending and all-equal input are checked against
Peters' exact counts (49 comparisons each; 25 swaps for the descending one), and the descending
input is checked to come out as 1, 2, ..., 50. A sorted input of 100000 elements must cost
exactly 99999 comparisons and no temp array at all (one run, nothing to merge).
Everything is compiled with `-Wall -Wextra -Werror` and `-fsanitize=address` (zero warnings,
no leaks).

## 6. Complexity analysis



## 7. Experimental evaluation



## 8. Legacy


