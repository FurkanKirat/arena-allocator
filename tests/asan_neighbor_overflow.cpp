// tests/asan_neighbor_overflow.cpp
#include "arena_allocator.h"

int main() {
    ArenaAllocator arena(256);
    char* a = arena.AllocArray<char>(16);
    char* b = arena.AllocArray<char>(16);
    (void)b;
    volatile char* p = a;
    p[16] = 'Q';
    return 0;
}