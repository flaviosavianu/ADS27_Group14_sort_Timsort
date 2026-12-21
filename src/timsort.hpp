#pragma once

#include <cstddef>

#include "metrics.hpp"

class SortBuffer {
public:
    explicit SortBuffer(std::size_t n);
    ~SortBuffer();

    SortBuffer(const SortBuffer& other);
    SortBuffer& operator=(const SortBuffer& other);
    SortBuffer(SortBuffer&& other);
    SortBuffer& operator=(SortBuffer&& other);

    int* begin() noexcept { return data; }
    int* end() noexcept { return data + size; }

private:
    int* data;
    std::size_t size;
};

std::size_t merge_compute_minrun(std::size_t n);

void sort(SortBuffer& buf, heritage::SortMetrics& m);
