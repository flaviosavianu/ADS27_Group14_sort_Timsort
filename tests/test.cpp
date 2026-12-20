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

    return 0;
}
