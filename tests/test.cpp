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

    for (int* q = buf.begin(); q != buf.end(); q++) {
        std::cout << *q << " ";
    }
    std::cout << "\n";

    // expected: 63 32 33 33
    std::cout << merge_compute_minrun(63) << " "
              << merge_compute_minrun(64) << " "
              << merge_compute_minrun(65) << " "
              << merge_compute_minrun(2112) << "\n";

    return 0;
}
