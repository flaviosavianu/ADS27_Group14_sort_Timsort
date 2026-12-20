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
