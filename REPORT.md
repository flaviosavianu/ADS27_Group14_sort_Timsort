# Timsort: an Algorithmic Heritage report

ADS 2026-27, Group 14. Members: Savianu Flavio Gabriel (261755) and Rocco Daoglio (261529)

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

- if N < 64, minrun = N (the whole array is sorted by insertion sort),
- otherwise "pick a minrun in range(32, 65) such that N/minrun is exactly a
  power of 2, or if that isn't possible, is close to, but strictly less than,
  a power of 2". Then the merges at the end are balanced.

His example: for N = 2112, minrun = 32 gives 66 runs, and the last merge combines 2048 elements
with only 64, which wastes work. "If we take minrun=33 in this case, then we're very likely to end up with 64
runs each of length 33, and then all merges are perfectly balanced."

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

**Pseudocode.** `[lo, start)` is already sorted, `[start, hi)` is not.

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
end, and converge at the middle" method, and "that can violate stability if
the slice contains any equal elements. Using a strict definition of
descending ensures that a descending run contains distinct elements."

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
artificially boosted to minrun elements with binary insertion sort (`listsort.txt`, "Runs"),
except at the end of the array, where the last run simply takes all the elements that are left.
The run is then pushed on the run stack and `merge_collapse` is called. When the whole array has
been split into runs, `merge_force_collapse` merges all runs still on the stack into one.

In random data natural runs are very short, so almost every run is boosted to exactly minrun
elements, this is what makes the merges balanced. Long natural runs are kept as they are, which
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
| sorts a Python list, handles an optional comparison function and errors (`goto fail`) | sorts the `int` array of a `SortBuffer` | the course interface |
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
        return                                      // cannot happen, kept as in the original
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
| checks only the top 3 runs (2002 rule) | the same | faithful to the source, see 3.10 for the 2015 bug |

### 3.7 Merging two runs: merge_lo, merge_hi and the temp array

**Idea [PAPER].** Merging adjacent runs in place without extra memory is "very
difficult" and slow for practical use, but with temp memory for min(A, B) elements it is easy (`listsort.txt`, "Merge
Memory"):

- If A is the smaller one (`merge_lo`), copy A to a temp array, leave B alone, and do the usual
  merge from left to right, from the temp array and B, writing into the place where A was. There
  is always a free slot to write to, because the number of free slots equals the number of
  elements still in the temp array. When B runs out first, the rest of the temp array is copied
  back, when A runs out first, the rest of B is already in place.
- If B is the smaller one (`merge_hi`, "merge_lo's mirror image"), copy B to the temp array and
  merge from right to left, taking the larger element each time and writing from the right end
  of where B was.

Because the shorter run is always copied, the temp array never needs more than N/2 elements.
One temp array is kept for the whole sort, in `MergeState`, and is only replaced by a bigger one
when a merge needs more room (`merge_getmem`), it is freed once at the end.

Stability: `merge_lo` takes from B only if B's element is strictly smaller, so on equal elements
A's goes first, `merge_hi` takes from A only if B's element is strictly smaller, so on equal
elements B's goes to the right. In both cases equal elements keep their original order.

**Pseudocode (the basic merge).** `na` and `nb` count the elements of A and B not merged yet.
In the pseudocode `A[...]` is the array being sorted and `tmp[...]` the temp array, positions
`pa` and `pb` are where the runs A and B start.
This is the merge in "one pair at a time" mode only, 3.9 shows the full `merge_lo` with the first
move, the shortcuts and galloping mode.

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
| `merge_lo` moves one element before the loop and stops at `na == 1` (`goto CopyB`), which relies on the trimming in `merge_at` | the same (see 3.9) | faithful to the source |
| `merge_hi` walks backwards with pointers (`*dest-- = *pa--`) | indexes counted from `pa` (`pa[na + nb - 1]`) | walking a pointer to before the start of an array is undefined behaviour in C++, with indexes the counters stop at 0 |
| "one pair at a time" mode, switching to galloping mode after `min_gallop` wins in a row | the same (see 3.9) | faithful to the source |
| elements moved with `memcpy` / `memmove` | plain loops | easier to read, and each move can be counted |
| `goto Succeed` / `goto CopyB` (`CopyA` in `merge_hi`) / `goto Fail` | `goto Succeed` / `CopyB` / `CopyA`, no `Fail` | same shape as the original, there is no error path with ints |

Counted metrics: each `<` in `m.comparisons`, each copy into or out of the temp array in
`m.buffer_moves`, each (re)allocation of the temp array in `m.alloc_count`, the largest temp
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
and it takes at most about twice as many comparisons as binary search. The search can start from any position, the "hint"
("Galloping Complication"), and jump left (-1, -3, -7, ...) or right. Peters only uses hint 0 (start
of the run) or n-1 (end of the run).

There are two versions, which differ only on equal elements:

- `gallop_left(key, a, n, hint)` returns k with a[k-1] < key <= a[k]: the place **before** the equal elements,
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
| `int` offsets, `lastofs` can become -1 (when the key goes before a[0]), then the binary search starts at `lastofs + 1` | `std::size_t`, and the range is computed directly as l = hint - ofs + 1, r = hint - lastofs | an unsigned number cannot be -1, the range [l, r] is the same, so the result is the same |
| `a += hint;` then `a[ofs]` / `a[-ofs]` | `a[hint + ofs]` / `a[hint - ofs]` | the pointer stays at the start of the array, easier to follow |
| `ofs = (ofs << 1) + 1;` with `if (ofs <= 0) ofs = maxofs;` (int overflow guard) | `ofs = 2 * ofs + 1;`, no guard | ofs < maxofs <= n before the jump, so 2·ofs + 1 never overflows a 64-bit `size_t` |
| returns -1 if a comparison fails | cannot fail | int comparisons |
| `assert`s on the ranges | none | the tests check the results instead |
| no counters | `m.comparisons` for each `<` | the metrics |

### 3.9 Galloping mode in merge_lo and merge_hi

**Idea [PAPER].** Many kinds of order in the data "reveal themselves" by how many times in a row
the winner of the merge comes from the same run (`listsort.txt`, "Merge Algorithms"). So the merge
starts in the usual "one pair at a time" mode, but counts the wins in a row. When one run has won
enough times, it switches to **galloping mode**: "we *search* B for where A[0] belongs, and move
over all the B's before that point in one chunk to the merge area, then move A[0] to the merge
area. Then we search A for where B[0] belongs, and similarly move a slice of A in one chunk." It
stays in galloping mode "until both searches find slices to copy less than MIN_GALLOP elements
long", then goes back to one pair at a time. The searches are the galloping searches of 3.8.

Why not always gallop ("Galloping with a Broken Leg")? Finding a place k positions away (k >= 1) costs
k + 1 comparisons one pair at a time, but 2·floor(lg k) + 2 comparisons by galloping: galloping
loses at k = 2 and k = 4, ties below 6, and only wins from k = 6 on. On random data long streaks
are rare (a streak of length k has probability 1/2^(k+1)), so galloping must not start too
easily. MIN_GALLOP = 7 wins in a row is "pretty strong evidence" that it will pay.

The threshold also adapts: `MergeState` keeps a variable `min_gallop`, set to MIN_GALLOP at the
start of the sort. "The longer we stay in galloping mode, the smaller min_gallop gets", and
"whenever the gallop loop doesn't pay, min_gallop is increased by one". It is kept from one merge
to the next. On random data it grows so large that galloping almost never starts, on very
structured data it can fall to 1.

Two shortcuts come from the trimming in `merge_at` (3.8), which guarantees that B[0] < A[0] and
that the last element of A is bigger than everything in B [PAPER, but only in `listobject.c`, see 3.10 item 10]:

- the **first move**: B[0] is the smallest element of all, so it is moved without a comparison,
- **CopyB**: when only one element of A is left, it is A's last element, so the rest of B is moved
  first and that element goes at the very end, again without comparisons.

`merge_hi` is the mirror image: the first move is A's last element (the largest of all), the
shortcut `CopyA` is used when only B[0] is left (it is smaller than everything in A), and the
searches start from the end of the runs (hints na-1 and nb-1, "Galloping Complication").

**Pseudocode.** As in 3.7, `A[...]` is the array being sorted and `tmp[...]` the temp array.
"move X" means: copy X to `A[dest]`, advance `dest` and X's position, and decrease X's count
(`na` or `nb`). After trimming, na >= 1 and nb >= 1.

```
MERGE-LO(pa, na, pb, nb)                    // na <= nb
    MERGE-GETMEM(na)
    copy A[pa..pa+na-1] into tmp
    dest = pa;  pa = start of tmp
    move A[pb]                              // first move: B[0] < A[0], no comparison
    if nb == 0  goto SUCCEED
    if na == 1  goto COPY-B
    loop forever
        acount = 0;  bcount = 0
        loop forever                        // "one pair at a time" mode
            if A[pb] < tmp[pa]              // B strictly smaller: take B (stable)
                move A[pb];  bcount = bcount + 1;  acount = 0
                if nb == 0  goto SUCCEED
                if bcount >= min_gallop  break
            else
                move tmp[pa];  acount = acount + 1;  bcount = 0
                if na == 1  goto COPY-B
                if acount >= min_gallop  break
        min_gallop = min_gallop + 1         // cancels the -1 of the first galloping step
        repeat                              // galloping mode
            if min_gallop > 1
                min_gallop = min_gallop - 1
            k = GALLOP-RIGHT(A[pb], tmp[pa..], na, 0)    // elements of A <= B[0]
            acount = k;  move k elements of tmp[pa..]
            if na == 1  goto COPY-B
            if na == 0  goto SUCCEED        // cannot happen, kept as in the original
            move A[pb]                      // B[0] is now the smallest
            if nb == 0  goto SUCCEED
            k = GALLOP-LEFT(tmp[pa], A[pb..], nb, 0)     // elements of B < A[0]
            bcount = k;  move k elements of A[pb..]
            if nb == 0  goto SUCCEED
            move tmp[pa]                    // A[0] is now the smallest
            if na == 1  goto COPY-B
        until acount < MIN_GALLOP and bcount < MIN_GALLOP
        min_gallop = min_gallop + 1         // galloping did not pay: harder to start again
SUCCEED:
    copy the na elements left in tmp to A[dest..]    // the rest of B is already in place
    return
COPY-B:                                     // na == 1: A's last element > all of B
    move the nb elements left of B to A[dest..]
    A[dest+nb] = tmp[pa]
```

`MERGE-HI` has the same structure, from the right: the first move is A's last element, in one
pair at a time mode B's last element wins unless it is strictly smaller (stable), in galloping
mode `k = GALLOP-RIGHT(B's last, A, na, na-1)` gives a block of na-k elements of A that are bigger
than B's last element, and `k = GALLOP-LEFT(A's last, tmp, nb, nb-1)` a block of nb-k elements of B
that are >= A's last element, `COPY-A` (nb == 1) moves what is left of A one place right and puts
B[0] in front.

**Differences from the original code [OURS].**

| Original (`listobject.c`, 2.3.7) | Ours | Why |
|---|---|---|
| a local copy `min_gallop = ms->min_gallop`, written back with `ms->min_gallop = min_gallop` | `ms.min_gallop` used directly | the same values, one variable less |
| `min_gallop -= min_gallop > 1;` | `if (ms.min_gallop > 1) ms.min_gallop--;` | the same, easier to read |
| blocks moved with `memcpy` / `memmove` | plain loops, in `merge_hi` the block of A is copied starting from the right end, and `CopyA` shifts A starting from the right end | the source and destination overlap and the destination is to the right, so copying from the left would overwrite elements before reading them, each move can be counted |
| `merge_hi` walks pointers backwards (`dest -= k; pa -= k;`) | indexes counted from `pa` | as in 3.7: no pointer before the start of the array |
| `int` counters (`acount`, `bcount`, `k`) | `std::size_t` | lengths are never negative |
| `goto Fail` when a comparison raises an exception | none | int comparisons cannot fail |

### 3.10 Ambiguities in the source

1. **"By induction" and the 2015 bug.** `listsort.txt` says that the two rules hold for the
   whole stack, so the stack stays small, but `merge_collapse` only checks the three runs on top.
   The paper by de Gouw and his co-authors (CAV 2015, "OpenJDK's java.utils.Collection.sort() is broken") showed that
   after a merge a rule can become false further down the stack, so the claim is not true in
   general. The sort still gives correct output, only the bound on the stack size is affected.
   For CPython's 85 slots this was not a problem in practice, but Java's smaller
   stack could overflow. We implement the 2002 rule, as in the source (see section 8).
2. **Error handling.** The original must stop cleanly if a Python comparison raises an exception,
   and has code for it in every function. With `int` keys a comparison cannot fail, so we leave
   this code out.

3. **merge_lo or merge_hi when the runs are equal.** "Merge Memory" says `merge_lo` is used if
   "A is smaller" and `merge_hi` if "B is smaller", without saying what happens when both have the
   same length, "Merge Algorithms" then says `merge_lo` "deals with runs where A <= B". The code
   (`na <= nb`) settles it: equal lengths use `merge_lo`. We do the same.

4. **"A form of binary search".** "Merge Memory" says the trimming uses "a form of binary search
   (more on that later)", and never says which search. The code shows it is galloping, starting from
   hint 0 for B[0] in A and from hint nb-1 for the last element of A in B, the hint itself is only explained later,
   in "Galloping Complication", and there only for `merge_hi`. We follow the code.
5. **Equal elements when trimming.** The text says "where B[0] should end up in A" and "where A[-1]
   should end up in B", but with equal elements there is more than one such place. Only the code
   says which: `gallop_right` (after the equal ones) for B[0], `gallop_left` (before the equal ones)
   for the last element of A. This is the choice that keeps the sort stable, and we use it.
6. **Only one direction in the text.** "Galloping" describes only the search from the left end,
   for `gallop_left` (B[2^(k-1) - 1] < A[0] <= B[2^k - 1]). Galloping to the left from a hint, and
   the `gallop_right` version, are only mentioned briefly in "Galloping Complication", the details
   are only in the code.
7. **MIN_GALLOP or min_gallop?** "Merge Algorithms" says galloping starts when the count of wins
   "reaches MIN_GALLOP", and only later adds that a variable `min_gallop` is used instead. The code
   uses the variable `min_gallop` to **enter** galloping mode, but the constant `MIN_GALLOP` to
   **stay** in it (`while (acount >= MIN_GALLOP || bcount >= MIN_GALLOP)`). We do the same.
8. **How min_gallop changes.** The text only says it gets smaller "the longer we stay in galloping
   mode" and is "increased by one" when galloping does not pay. The exact rule is only in the code:
   -1 at every galloping step (never below 1), +1 just before galloping mode starts (so the first
   step leaves it unchanged), and +1 when galloping mode ends. We follow the code.
9. **Order of the two searches.** "Merge Algorithms" describes galloping mode as first searching B
   for where A[0] belongs, then searching A for where B[0] belongs. In `merge_lo` the code does it the
   other way round: first `gallop_right` for B[0] in A, then `gallop_left` for A[0] in B. The merged
   result is the same either way, but the comparison counts can differ, we follow the code.
10. **The first move and CopyB / CopyA.** The text never mentions them: moving B[0] (in `merge_hi`,
    A's last element) without a comparison, and finishing with `CopyB` / `CopyA` when one element is
    left, are only in the code. They are correct only because of the trimming in `merge_at` (3.8).
    We keep them, so our comparison counts are the same as the original's.

## 4. Implementation

### 4.1 SortBuffer [OURS, following the provided interface]

The provided interface asks for a class `SortBuffer` with a raw pointer `int* data`, a
`size_t size`, an explicit constructor, a destructor and `begin()` / `end()`. Our class:

- the constructor allocates `new int[n]`, the destructor releases it with `delete[]`,
- `begin()` returns `data`, `end()` returns `data + size` (pointer arithmetic),
- it also follows the rule of five: copy constructor and copy assignment make a deep copy
  (a new array, element by element), while move constructor and move assignment take over the
  pointer and leave the source empty (`nullptr`, size 0). The slides require the rule of five
  only for `LimbBuffer`, we apply it here too, so that copying a `SortBuffer` can never cause
  two objects to delete the same memory.

### 4.2 Code layout and memory [OURS]

- `src/timsort.hpp` declares `SortBuffer`, `merge_compute_minrun` and
  `sort(SortBuffer&, heritage::SortMetrics&)`, `src/timsort.cpp` holds all the bodies. The other
  functions (`binarysort`, `count_run`, ..., `merge_at`) are only used inside `timsort.cpp`, so they
  are not in the header. `src/metrics.hpp` is the official course file, unchanged.
- No standard containers are used. The run stack is a plain array of 85 `Run`s inside
  `MergeState`, which lives on the call stack of `sort`. The temp array is a raw heap array
  (`new int[]`), shared by all the merges of one sort, and released with `delete[]` at the end of
  `sort`. Peak temp memory is at most N/2 ints.
- Elements are `int`, lengths and positions `std::size_t` (unsigned, 64-bit on current machines),
  so arrays of any size that fits in memory can be sorted.
- Build: g++ with `-std=c++20 -O2 -Wall -Wextra -Werror` (zero warnings) and
  `-fsanitize=address`, which reports any leak or out-of-bounds access (see README.md).

### 4.3 Metrics [OURS, following metrics.hpp]

| Field of `heritage::SortMetrics` | What we count |
|---|---|
| `comparisons` | every `<` between two elements, in all functions |
| `element_swaps` | every swap in `reverse_slice` (floor(len/2) per descending run) |
| `buffer_moves` | every element copied into the temp array or out of it |
| `alloc_count` | every (re)allocation of the temp array in `merge_getmem` |
| `peak_aux_bytes` | the largest temp array, in bytes |
| `elapsed_us` | the time of the whole `sort`, with `heritage::ScopedTimer` |

Moves inside the array that do not touch the temp array (the shifts in `binarysort`, the moves
of B in `merge_lo` and of A in `merge_hi`) have no field in `SortMetrics` and are not counted.
`sort` does not reset the metrics: the counters add up over several calls, so `m.reset()` must be
called between two measurements.

## 5. Testing

`tests/test.cpp` checks that a `SortBuffer` can be filled and read
back, and prints `merge_compute_minrun` for 63, 64, 65 and 2112 (expected 63 32 33 33).
`sort` is checked against `std::sort` (the trusted reference) on random arrays of every size
from 0 to 63, and of sizes 64, 65, 100, 1000, 2112, 10000 and 100000 (these need merging). For N = 50, sorted, strictly descending and all-equal input are checked against
Peters' exact counts (49 comparisons each, 25 swaps for the descending one), and the descending
input is checked to come out as 1, 2, ..., 50. A sorted input of 100000 elements must cost
exactly 99999 comparisons and no temp array at all (one run, nothing to merge).
An input of 900 sorted elements followed by 100 random ones forces `merge_hi` (the short runs
are on the right) and is checked against `std::sort`. The temp array must also stay within 400
bytes (B has at most 100 elements), which would fail if `merge_lo` copied the long run instead. On 100000 random ints the largest temp
array must be at most N/2 = 50000 ints (it is), and the number of allocations is printed (15).
Trimming is checked twice. 128 elements in 4 blocks of 32 (each block with its first two elements
swapped, so each becomes one run after `binarysort`) are 4 runs already in order: every merge is
skipped, so the result is sorted with 0 allocations. 0..499 followed by 250..749 are two runs of
500 that overlap only in the middle: after trimming only 249 elements are copied, so the peak temp
array is 996 bytes instead of 2000. Both results are checked against the expected order.
Galloping mode is checked with two runs of 1000 made of blocks of 100 (A = 0..99, 200..299, ...,
B = 100..199, 300..399, ...), so the merge takes turns between long streaks. The result must be
0..1999, and the sort costs 2271 comparisons: 1999 to find the two runs and only 272 for the
merge.
Merging A with B (3.6) is checked with three runs of 100, 50 and 200 elements: A is shorter than
C, so A and B are merged first. The result is checked against `std::sort`, and the peak temp array
must be 596 bytes (merging B with C first would give a different size).
The other boundary cases are a last run of only one element (0..99 followed by -1), and 1000 random
elements with negative numbers, `INT_MIN` and `INT_MAX`. Copy assignment, move constructor and
move assignment of `SortBuffer` are checked directly, the copy constructor is used in the tests
above.
Every result is also checked automatically: the last line prints the number of failed checks, and
the program returns 1 if there are any. Only the number of allocations on random input is printed
without a check.
Everything is compiled with `-Wall -Wextra -Werror` and `-fsanitize=address` (zero warnings,
no leaks).
The expected output of every line is listed in README.md.

**Limitations.**

- The keys are `int`, so two equal elements cannot be told apart and stability cannot be seen in
  the output. It follows from the code: every comparison takes the element from the right run only
  when it is strictly smaller, and descending runs are strictly descending (3.4, 3.7, 3.8).
- The largest test has 100,000 elements, far too few to reach the 85-slot limit of the run stack
  (3.10, item 1).

## 6. Complexity analysis



## 7. Experimental evaluation



## 8. Legacy


