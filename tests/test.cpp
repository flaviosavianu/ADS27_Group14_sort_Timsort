#include <algorithm>
#include <cstdlib>
#include <iostream>

#include "timsort.hpp"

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

    // expected: 63 32 33 33
    std::cout << merge_compute_minrun(63) << " "
              << merge_compute_minrun(64) << " "
              << merge_compute_minrun(65) << " "
              << merge_compute_minrun(2112) << "\n";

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

    return 0;
}
