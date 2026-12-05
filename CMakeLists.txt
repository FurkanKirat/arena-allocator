cmake_minimum_required(VERSION 3.21)
project(ArenaAllocator VERSION 1.2.0)

set(CMAKE_CXX_STANDARD 20)

# ASan option (Disabled by default; we can enable it using -DENABLE_ASAN=ON when testing)
option(ENABLE_ASAN "Enable AddressSanitizer" OFF)

add_library(arena_lib INTERFACE
        include/arena_allocator.h
)

target_include_directories(arena_lib INTERFACE include)

add_subdirectory(examples)
add_subdirectory(benchmarks)
enable_testing()
add_subdirectory(tests)

set(TEST_TARGETS unit_tests)
if(ENABLE_ASAN)
    list(APPEND TEST_TARGETS asan_neighbor_overflow)
endif()

add_custom_target(check
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure -C $<CONFIG>
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    DEPENDS ${TEST_TARGETS}
    USES_TERMINAL
)