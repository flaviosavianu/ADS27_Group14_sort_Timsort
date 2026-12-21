# Timsort: an Algorithmic Heritage report

ADS 2026-27, Group 14. Members: Savianu Flavio Gabriel (261755) and Rocco Daoglio(261529)

Notation: **[PAPER]** marks what comes from Tim Peters' sources, **[OURS]** marks our own decisions.

## 1. Sources and bibliography



## 2. Historical context



## 3. Reconstruction

### 3.1 Primary sources used

- T. Peters, `listsort.txt`, design note for the CPython list sort, 2002. We use the version
  shipped with Python 2.3.7: https://github.com/python/cpython/blob/v2.3.7/Objects/listsort.txt
- T. Peters, `Objects/listobject.c`, CPython 2.3.7, the original C implementation:
  https://github.com/python/cpython/blob/v2.3.7/Objects/listobject.c

The design note explains why each choice was made. The C code shows the exact details. Our
function names follow the ones in `listobject.c`, so each part can be compared with the original.

### 3.2 Computing minrun

**Idea [PAPER].** Timsort splits the array into runs. Runs shorter than minrun are extended
with binary insertion sort until they have minrun elements. Peters picks minrun so that:

- if N < 64, minrun = N (the whole array is sorted by insertion sort);
- otherwise pick a minrun in range(32, 65) such that N/minrun is exactly a
  power of 2, or if that isn't possible, is close to, but strictly less than,
  a power of 2. Then the merges at the end are balanced.

His example: for N = 2112, minrun = 32 gives 66 runs, and the last merge combines 2048 elements
with only 64, which wastes work. If we take minrun = 33 in this case, then we're very likely to end up with 64
runs each of length 33, and then all merges are perfectly balanced.

The rule in `listsort.txt`: "take the first 6 bits of N, and add 1 if any of the remaining bits
are set."

**Pseudocode.**

```
MERGE-COMPUTE-MINRUN(n)
    // becomes 1 if a 1 bit is dropped
    r = 0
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
| `int n`, returns `int` | `std::size_t` | the standard C++ type for sizes, matches `SortBuffer`, avoids signed/unsigned warnings, which `-Werror` turns into errors |
| `r \|= n & 1;` | `if (n % 2 == 1) r = 1;` | same result, easier to read |
| `n >>= 1;` | `n = n / 2;` | same result, easier to read |
| `assert(n >= 0);` | removed | `std::size_t` can never be negative |

### 3.3 Binary insertion sort

**Idea [PAPER].** Short runs are extended to minrun elements with binary insertion sort, and
when N < 64 it is used to sort the whole array. For each new element (the pivot), a binary
search finds its place in the sorted part on its left, the larger elements shift one place right
and the pivot goes into the vacant position. If there are elements equal to the pivot, the search stops
after them, which is why the sort is stable. Binary search keeps comparisons low (about
log2(k) per element), which matters in Python where a comparison is expensive, the shifting is
cheap because it is just moving memory.

**Pseudocode.** `[lo, start)` is already sorted; `[start, hi)` is not.

```
BINARYSORT(lo, hi, start)
    if start == lo
        start = start + 1
    for each position s from start to hi - 1
        pivot = A[s]
        l = lo, r = s
        // pivot >= all of A[lo..l-1], pivot < all of A[r..s-1]
        while l < r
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
| `PyObject **` pointers, Python comparison | `int*` pointers, `<` on ints | the interface sorts `int` |
| `do { ... } while (l < r);` | `while (l < r) { ... }` | the same here, because l < r is always true at the start |
| `(r - l) >> 1` | `(r - l) / 2` | same result, easier to read |
| returns `-1` if a comparison fails (Python exception) | returns nothing | comparing two ints cannot fail |
| no counters | `m.comparisons++` before each `<` | the metrics |

**The `sort` function [OURS].** `sort(SortBuffer&, SortMetrics&)` returns when
there are fewer than 2 elements (same behaviour `listsort` in the original), otherwise it runs the main loop in 3.5, which calls
`binarysort` only for runs shorter than minrun. The running time goes into `m.elapsed_us` with the course's `heritage::ScopedTimer`.

### 3.4 Runs: count_run and reverse_slice

**Idea [PAPER].** Timsort looks for order that is already in the data. `count_run` returns the
number of elements of the run that starts at the current position. As we can read in Peters' paper (`listsort.txt`,
"Runs"), a run is either "ascending", which means non-decreasing (`a0 <= a1 <= a2 <= ...`), or
"descending", which means strictly decreasing (`a0 > a1 > a2 > ...`). A run is at least 2 long,
unless it starts at the last element.

A descending run is reversed in place with `reverse_slice` via the fast "swap elements starting at each
end, and converge at the middle" method, and that can violate stability if
the slice contains any equal elements.  Using a strict definition of
descending ensures that a descending run contains distinct elements.

**Pseudocode.**

```
// returns (n, descending)
COUNT-RUN(lo, hi)
    descending = false
    if lo + 1 == hi
        return (1, false)
    n = 2
    // going down
    if A[lo+1] < A[lo]
        descending = true
        for i = lo + 2 to hi - 1
            if A[i] < A[i-1]
                n = n + 1
            else
                break
    // going up (or equal)
    else
        for i = lo + 2 to hi - 1
            if A[i] < A[i-1]
                break
            n = n + 1
    return (n, descending)

// reverses A[lo..hi-1]
REVERSE-SLICE(lo, hi)
    hi = hi - 1
    while lo < hi
        swap A[lo] and A[hi]
        lo = lo + 1
        hi = hi - 1
```

The code only uses <, like Peters' (Python's sort is defined with "less than" only). "Ascending" (A[i] >= A[i-1]) 
is therefore tested as "A[i] < A[i-1] is false": the run continues until an element is smaller than the one
before it.

**Differences from the original code [OURS].**

| Original (`listobject.c`, 2.3.7) | Ours | Why |
|---|---|---|
| `int *descending` (output through a pointer, 0 or 1) | `bool& descending` | a reference and a `bool` are the plain C++ way to return a yes/no value |
| returns `int`, `-1` if a comparison fails | returns `std::size_t`, cannot fail | comparing two ints cannot fail |
| `IFLT(...) ; else break;` (macro with an empty branch) | normal `if / else` | easier to read |
| no counters | `m.comparisons` for each `<`, `m.element_swaps` for each swap | the metrics |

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
| run stack and temp memory together in `MergeState` | the same | faithful to the source (see 3.7) |
| no counters, no timing | `heritage::ScopedTimer` adds the time to `m.elapsed_us` | the course metrics |

### 3.6 The run stack and the merge pattern

**Idea [PAPER].** Because of stability, only two consecutive runs may be merged: with runs
A, B, C, merging A with C first could move an element of A past an equal element of B
(`listsort.txt`, "The Merge Pattern") so merging must be done as (A+B)+C or A+(B+C) instead.
The runs not merged yet are kept on a stack, in the same order as in the array, each as (start, length).

Peters wants to delay merging, in order to exploit patterns that may come up later, but also to merge soon,
to exploit that the run just found is still high in the memory hierarchy. We also can't delay merging
"too long" because it consumes memory to remember the runs that are still unmerged, and the stack has a fixed size.
His compromise keeps two rules ("invariants") on the lengths A, B, C of the three runs on top of the stack (C on top):

1. A > B + C
2. B > C

If rule 1 is broken, B is merged with the smaller of A and C ("ties favor C, for the
freshness-in-cache reason"), if only rule 2 is broken, B is merged with C. This repeats until
both rules hold. Rule 2 makes the lengths decrease towards the top, rule 1 implies that, reading the 
lengths right to left, the pending-run lengths grow at least as fast as the Fibonacci numbers, so the 
stack has at most about log_phi(N) entries (phi = 1.618...), and 85 slots are enough. On random data all runs have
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
    // trimming (see 3.8)
    k = GALLOP-RIGHT(A[pb], pa, na, 0)              // where B[0] goes in A
    pa = pa + k;  na = na - k                       // A's first k are already in place
    if na == 0
        return                                      // the runs were already in order
    nb = GALLOP-LEFT(A[pa+na-1], pb, nb, nb - 1)    // where A's last goes in B
    if nb == 0
        return                                      // B's last part is already in place
    if na <= nb
        MERGE-LO(pa, na, pb, nb)                    // copy the shorter run, A
    else
        MERGE-HI(pa, na, pb, nb)                    // copy the shorter run, B
```

**Differences from the original code [OURS].**

| Original (`listobject.c`, 2.3.7) | Ours | Why |
|---|---|---|
| `struct s_slice { PyObject **base; int len; }` | `struct Run { int* base; std::size_t len; }` | ints, and `size_t` for lengths |
| loop variable called `n`, next to `ms->n` | called `i` | two different things called `n` were confusing |
| `merge_at` first trims A and B with `gallop_right` / `gallop_left`, then calls `merge_lo` if na <= nb, else `merge_hi` | the same | faithful to the source (see 3.8) |
| functions return `-1` on a comparison error | `void` | int comparisons cannot fail |
| we keep Peters' 2002 rule (only the top 3 runs are checked) | the same | faithful to the source; see 3.9 for the 2015 bug |

### 3.7 Merging two runs: merge_lo, merge_hi and the temp array

**Idea [PAPER].** Merging adjacent runs in place without extra memory is "very
difficult" and slow for practical use, but with temp memory for min(A, B) elements it is easy (`listsort.txt`, "Merge
Memory"):

- If A is the smaller one (`merge_lo`), copy A to a temp array, leave B alone, and do the usual
  merge from left to right, from the temp array and B, writing into the place where A was. There
  is always a free slot to write to, because the number of free slots equals the number of
  elements still in the temp array. When B runs out first, the rest of the temp array is copied
  back; when A runs out first, the rest of B is already in place.
- If B is the smaller one (`merge_hi`, "merge_lo's mirror image"), copy B to the temp array and
  merge from right to left, taking the larger element each time and writing from the right end
  of where B was.

Because the shorter run is always copied, the temp array never needs more than N/2 elements.
One temp array is kept for the whole sort, in `MergeState`, and is only replaced by a bigger one
when a merge needs more room (`merge_getmem`); it is freed once at the end.

Stability: `merge_lo` takes from B only if B's element is strictly smaller, so on equal elements
A's goes first; `merge_hi` takes from A only if B's element is strictly smaller, so on equal
elements B's goes to the right. In both cases equal elements keep their original order.

**Pseudocode.** `na` and `nb` count the elements of A and B not merged yet.

```
MERGE-GETMEM(need)
    if need <= alloced
        return                              // the temp array is big enough
    delete tmp                              // old content not needed: no copy
    tmp = new array of need elements
    alloced = need

MERGE-LO(pa, na, pb, nb)                    // na <= nb
    MERGE-GETMEM(na)
    copy A[pa..pa+na-1] into tmp
    dest = pa;  pa = start of tmp
    while na > 0 and nb > 0
        if A[pb] < tmp[pa]                  // B strictly smaller: take B (stable)
            A[dest] = A[pb];  pb = pb + 1;  nb = nb - 1
        else
            A[dest] = tmp[pa];  pa = pa + 1;  na = na - 1
        dest = dest + 1
    copy the na elements left in tmp to A[dest..]   // the rest of B is already in place

MERGE-HI(pa, na, pb, nb)                    // na > nb; positions counted from pa
    MERGE-GETMEM(nb)
    copy B[pb..pb+nb-1] into tmp
    while na > 0 and nb > 0
        if tmp[nb-1] < A[pa+na-1]           // A's last is larger: take A
            A[pa+na+nb-1] = A[pa+na-1];  na = na - 1
        else                                // B's last is larger or equal: take B (stable)
            A[pa+na+nb-1] = tmp[nb-1];  nb = nb - 1
    copy the nb elements left in tmp to A[pa..pa+nb-1]   // the rest of A is already in place
```

**Differences from the original code [OURS].**

| Original (`listobject.c`, 2.3.7) | Ours | Why |
|---|---|---|
| `MergeState` starts with a built-in array of 256 slots (`temparray`), so small merges need no allocation | no built-in array: `a = nullptr`, allocated on the first merge | simpler, raw heap arrays for scratch buffers |
| `merge_getmem` uses `PyMem_Free` / `PyMem_Malloc` | `delete[]` / `new int[]` | C++ |
| `merge_lo` moves one element before the loop and stops at `na == 1` (`goto CopyB`), which relies on the trimming in `merge_at` | no extra first move; the loop simply runs while `na > 0 and nb > 0` | simpler; these shortcuts only save a few comparisons, and we add them with galloping mode |
| `merge_hi` walks backwards with pointers (`*dest-- = *pa--`) | indexes counted from `pa` (`pa[na + nb - 1]`) | walking a pointer to before the start of an array is undefined behaviour in C++, with indexes the counters stop at 0 |
| "one pair at a time" mode, switching to galloping mode after `min_gallop` wins in a row | only "one pair at a time" (for now) | galloping comes next |
| elements moved with `memcpy` / `memmove` | plain loops | easier to read, and each move can be counted |
| `goto Succeed` / `goto CopyB` / `goto Fail` | normal loops | there is no error path with ints |

Counted metrics: each `<` in `m.comparisons`; each copy into or out of the temp array in
`m.buffer_moves`; each (re)allocation of the temp array in `m.alloc_count`; the largest temp
array, in bytes, in `m.peak_aux_bytes`. On 100000 random ints the temp array is allocated only
15 times (a new array for every merge would mean thousands), and its peak stays within N/2.

### 3.8 Galloping search and trimming in merge_at

**Idea [PAPER].** Before two runs A and B are merged, `merge_at` looks for parts that are already
in their final place (`listsort.txt`, "Merge Memory"): "we first do a form of binary search [...]
to see where B[0] should end up in A. Elements in A preceding that point are already in their
final positions, effectively shrinking the size of A. Likewise we also search to see where A[-1]
should end up in B, and elements of B after that point can also be ignored. This cuts the amount
of temp memory needed by the same amount." (Peters uses Python notation: A[-1] is the last element
of A, `pa[na - 1]` in our code.) If all of A is <= B[0], the two runs are already in
order and nothing is merged at all.

The "form of binary search" is **galloping** (`listsort.txt`, "Galloping"): to find where a key
belongs in a sorted run, compare it with the elements at offsets 1, 3, 7, 15, ..., 2^k - 1 until
it is passed, then do a normal binary search inside the last jump. This takes about 2·lg(k)
comparisons when the answer is k places away, so it is fast when the answer is near the start,
and never much worse than binary search. The search can start from any position, the "hint"
("Galloping Complication"), and jump left (-1, -3, -7, ...) or right. Peters only uses hint 0 (start
of the run) or n-1 (end of the run).

There are two versions, which differ only on equal elements:

- `gallop_left(key, a, n, hint)` returns k with a[k-1] < key <= a[k]: the place **before** the equal elements;
- `gallop_right(key, a, n, hint)` returns k with a[k-1] <= key < a[k]: the place **after** the equal elements.

Stability decides which one is used where. B[0] is searched in A with `gallop_right`, so elements
of A equal to B[0] count as "already in place" (they must stay before B[0]). The last element of A is searched in B
with `gallop_left`, starting from the end of B (hint nb-1), so elements of B equal to it are
still merged (they must stay after it).

**Pseudocode.** `a[0..n-1]` is sorted, 0 <= hint < n. The jumps find a range [l, r] that must
contain the answer, then binary search finishes the job.

```
GALLOP-LEFT(key, a, n, hint)
    lastofs = 0;  ofs = 1
    if a[hint] < key                        // key is right of hint
        maxofs = n - hint
        while ofs < maxofs and a[hint+ofs] < key
            lastofs = ofs;  ofs = 2·ofs + 1        // offsets 1, 3, 7, 15, ...
        ofs = min(ofs, maxofs)
        // now a[hint+lastofs] < key <= a[hint+ofs]
        l = hint + lastofs + 1;  r = hint + ofs
    else                                    // key <= a[hint]: key is left of hint
        maxofs = hint + 1
        while ofs < maxofs and not (a[hint-ofs] < key)
            lastofs = ofs;  ofs = 2·ofs + 1
        ofs = min(ofs, maxofs)
        // now a[hint-ofs] < key <= a[hint-lastofs]
        l = hint - ofs + 1;  r = hint - lastofs
    while l < r                             // binary search: first r with key <= a[r]
        mid = l + floor((r - l) / 2)
        if a[mid] < key
            l = mid + 1
        else
            r = mid
    return r
```

`GALLOP-RIGHT` is the same with the tests turned around: it goes left while `key < a[hint-ofs]`,
right while `not (key < a[hint+ofs])`, and the binary search looks for the first r with key < a[r].

**Differences from the original code [OURS].**

| Original (`listobject.c`, 2.3.7) | Ours | Why |
|---|---|---|
| `int` offsets; `lastofs` can become -1 (when the key goes before a[0]), then the binary search starts at `lastofs + 1` | `std::size_t`, and the range is computed directly as l = hint - ofs + 1, r = hint - lastofs | an unsigned number cannot be -1; the range [l, r] is the same, so the result is the same (checked against `std::lower_bound` / `std::upper_bound` for every key and hint) |
| `a += hint;` then `a[ofs]` / `a[-ofs]` | `a[hint + ofs]` / `a[hint - ofs]` | the pointer stays at the start of the array, easier to follow |
| `ofs = (ofs << 1) + 1;` with `if (ofs <= 0) ofs = maxofs;` (int overflow guard) | `ofs = 2 * ofs + 1;`, no guard | ofs < maxofs <= n before the jump, so 2·ofs + 1 never overflows a 64-bit `size_t` |
| returns -1 if a comparison fails | cannot fail | int comparisons |
| `assert`s on the ranges | none | the tests check the results instead |
| no counters | `m.comparisons` for each `<` | the metrics |

### 3.9 Ambiguities in the source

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

3. **merge_lo or merge_hi when the runs are equal.** "Merge Memory" says `merge_lo` is used if
   "A is smaller" and `merge_hi` if "B is smaller", without saying what happens when both have the
   same length; "Merge Algorithms" then says `merge_lo` "deals with runs where A <= B". The code
   (`na <= nb`) settles it: equal lengths use `merge_lo`. We do the same.

4. **"A form of binary search".** "Merge Memory" says the trimming uses "a form of binary search
   (more on that later)", and never says which search. The code shows it is galloping, starting from
   hint 0 for B[0] in A and from hint nb-1 for the last element of A in B; the hint itself is only explained later,
   in "Galloping Complication", and there only for `merge_hi`. We follow the code.
5. **Equal elements when trimming.** The text says "where B[0] should end up in A" and "where A[-1]
   should end up in B", but with equal elements there is more than one such place. Only the code
   says which: `gallop_right` (after the equal ones) for B[0], `gallop_left` (before the equal ones)
   for the last element of A. This is the choice that keeps the sort stable, and we use it.
6. **Only one direction in the text.** "Galloping" describes only the search from the left end,
   for `gallop_left` (B[2^(k-1) - 1] < A[0] <= B[2^k - 1]). Galloping to the left from a hint, and
   the `gallop_right` version, are only in the code.

(more to be added with galloping mode)

## 4. Implementation

### 4.1 SortBuffer [OURS, following the provided interface]

The course interface asks for a class `SortBuffer` with a raw pointer `int* data`, a
`size_t size`, an explicit constructor, a destructor and `begin()` / `end()`. Our class:

- the constructor allocates `new int[n]`, the destructor releases it with `delete[]`;
- `begin()` returns `data`, `end()` returns `data + size` (pointer arithmetic);
- it also follows the rule of five: copy constructor and copy assignment make a deep copy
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
An input of 900 sorted elements followed by 100 random ones forces `merge_hi` (the short runs
are on the right) and is checked against `std::sort`. On 100000 random ints the largest temp
array must be at most N/2 = 50000 ints (it is), and the number of allocations is printed (15).
Trimming is checked twice. 128 elements in 4 blocks of 32 (each block with its first two elements
swapped, so each becomes one run after `binarysort`) are 4 runs already in order: every merge is
skipped, so the result is sorted with 0 allocations. 0..499 followed by 250..749 are two runs of
500 that overlap only in the middle: after trimming only 249 elements are copied, so the peak temp
array is 996 bytes instead of 2000. Both results are checked against the expected order.
Everything is compiled with `-Wall -Wextra -Werror` and `-fsanitize=address` (zero warnings,
no leaks).

## 6. Complexity analysis



## 7. Experimental evaluation



## 8. Legacy


