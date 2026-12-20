cmake_minimum_required(VERSION 3.20)
project(Timsort CXX)

set(CMAKE_CXX_STANDARD 20)
add_compile_options(-O2 -Wall -Wextra -Werror -fsanitize=address)
add_link_options(-fsanitize=address)

add_executable(test tests/test.cpp src/timsort.cpp)
target_include_directories(test PRIVATE src)
