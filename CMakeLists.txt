cmake_minimum_required(VERSION 3.10)
project(ArenaAllocator VERSION 1.0)

set(CMAKE_CXX_STANDARD 20)

# ASan option (Disabled by default; we can enable it using -DENABLE_ASAN=ON when testing)
option(ENABLE_ASAN "Enable AddressSanitizer" OFF)

add_library(arena_lib INTERFACE
        include/arena_allocator.h
)

target_include_directories(arena_lib INTERFACE include)

add_subdirectory(examples)
add_subdirectory(tests)
add_subdirectory(benchmarks)
