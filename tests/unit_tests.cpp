#include <cstdlib>
#include <iostream>
#include "arena_allocator.h"
#include <limits>

#if defined(__has_feature)
#  if __has_feature(address_sanitizer)
#    define TEST_ASAN_ENABLED 1
#  endif
#elif defined(__SANITIZE_ADDRESS__)
#  define TEST_ASAN_ENABLED 1
#endif

#ifdef TEST_ASAN_ENABLED
#  include <sanitizer/asan_interface.h>
#endif

int g_failedTests = 0;

#define TEST_ASSERT(cond,msg) \
    if (!(cond)) { \
        std::cerr << "[FAIL] " << msg << " in " << __FILE__ << ":" << __LINE__ << "\n"; \
        std::exit(1); \
    } else { \
        std::cout << "[PASS] " << msg << "\n"; \
    }

void TestAlignment() {
    ArenaAllocator arena = ArenaAllocator(1024);

    // Test Case: Verify that allocations respect memory alignment requirements.
    // Misaligned memory can cause performance penalties or crashes on some architectures (e.g., ARM).
    char* c = arena.New<char>('A');

    double* d = arena.New<double>(3.14);

    uintptr_t addr = reinterpret_cast<uintptr_t>(d);
    TEST_ASSERT(addr % alignof(double) == 0, "Address must be aligned to 8 bytes");
}

void TestOutOfMemory() {
    ArenaAllocator arena(100);

    // Test Case: Ensure the allocator gracefully handles OOM (Out Of Memory) scenarios
    // by returning nullptr instead of causing a buffer overflow.
    void* block1 = arena.Alloc(80);
    TEST_ASSERT(block1 != nullptr, "First allocation should succeed");

    void* block2 = arena.Alloc(50);
    TEST_ASSERT(block2 == nullptr, "Allocation exceeding capacity should return nullptr");
}

void TestReset() {
    ArenaAllocator arena(1024);

    void* firstAddress = arena.Alloc(100);
    arena.Reset();
    void* secondAddress = arena.Alloc(100);

    TEST_ASSERT(firstAddress == secondAddress, "After Reset, allocator should start from the beginning");
}

void TestArrayAllocation() {
    ArenaAllocator arena(1024);

    int count = 5;
    int* numbers = arena.AllocArray<int>(count);

    TEST_ASSERT(numbers != nullptr, "Array allocation should succeed");

    for (int i = 0; i < count; i++) {
        numbers[i] = i * 10;
    }

    TEST_ASSERT(numbers[4] == 40, "Should be able to read/write last element");

    uintptr_t addr0 = reinterpret_cast<uintptr_t>(&numbers[0]);
    uintptr_t addr1 = reinterpret_cast<uintptr_t>(&numbers[1]);

    TEST_ASSERT(addr1 - addr0 == sizeof(int), "Array elements must be contiguous");
}

// Compile-time constraint verification using C++20 concepts
struct TrivialObj {
    int x;
    float y;
};

struct NonTrivialObj {
    ~NonTrivialObj() {} // Custom destructor
};

template <typename T>
concept CanNewInArena = requires(ArenaAllocator& a) {
    a.New<T>();
};

template <typename T>
concept CanAllocArrayInArena = requires(ArenaAllocator& a) {
    a.AllocArray<T>(1);
};

void TestTriviallyDestructibleConstraint() {
    static_assert(CanNewInArena<TrivialObj>, "Trivial types must be allowed in New<T>");
    static_assert(CanAllocArrayInArena<TrivialObj>, "Trivial types must be allowed in AllocArray<T>");

    static_assert(!CanNewInArena<NonTrivialObj>, "Non-trivial types must be rejected in New<T>");
    static_assert(!CanNewInArena<std::string>, "std::string must be rejected in New<T>");
    static_assert(!CanAllocArrayInArena<std::string>, "std::string must be rejected in AllocArray<T>");

    TEST_ASSERT(true, "Compile-time trivially destructible constraints verified");
}

void TestAsanPoisoning() {
#ifdef TEST_ASAN_ENABLED
    auto arena = ArenaAllocator(256);

    char* c = arena.New<char>('A');
    TEST_ASSERT(!__asan_address_is_poisoned(c), "Char address must not be poisoned");
    TEST_ASSERT(__asan_address_is_poisoned(c + 1), "Padding after char must remain poisoned");

    double* d = arena.New<double>(3.14);
    TEST_ASSERT(!__asan_address_is_poisoned(d), "Double address must not be poisoned");
    TEST_ASSERT(__asan_address_is_poisoned(reinterpret_cast<char*>(d) + sizeof(double)), "Byte after double must be poisoned");

    auto marker = arena.GetMarker();
    int* arr = arena.NewArray<int>(5, 1);
    TEST_ASSERT(!__asan_address_is_poisoned(arr), "Array must not be poisoned after allocation");

    arena.ResetToMarker(marker);
    TEST_ASSERT(__asan_address_is_poisoned(arr), "Marker reset must poison rolled-back array");
    TEST_ASSERT(!__asan_address_is_poisoned(c), "Char before marker must stay unpoisoned");
    TEST_ASSERT(!__asan_address_is_poisoned(d), "Double before marker must stay unpoisoned");

    arena.Reset();
    TEST_ASSERT(__asan_address_is_poisoned(c), "Full reset must poison char");
    TEST_ASSERT(__asan_address_is_poisoned(d), "Full reset must poison double");

    // After a reset, a new int is placed within the 0–3 range; the 0th byte (c) is cleared, but the 8th byte (d) remains "poisoned"!    
    int* i = arena.New<int>(99);
    TEST_ASSERT(!__asan_address_is_poisoned(i), "New allocation after reset must not be poisoned");
    TEST_ASSERT(__asan_address_is_poisoned(d), "Old double address beyond new int must remain poisoned");
#else
    std::cout << "[SKIP] ASan is not enabled\n";
#endif
}

void TestOverflowAlloc(){
    auto arena = ArenaAllocator(256);
    (void)arena.Alloc(8, 8); //m_offset must be greater than 0; otherwise, the total will not overflow.
    const size_t before = arena.GetUsedMemory();
    void* huge = arena.Alloc(std::numeric_limits<size_t>::max() - 4);

    TEST_ASSERT(arena.GetUsedMemory() == before , "Overflow must not use any memory at Alloc");
    TEST_ASSERT(huge == nullptr, "Overflow must not return a valid pointer at Alloc");
}

void TestOverflowAllocArray(){
    auto arena = ArenaAllocator(256);

    // 8 * count overflows and wraps back to 8: sizeof(T) must be > 1
    void* huge = arena.AllocArray<uint64_t>(std::numeric_limits<size_t>::max()/8 + 2);

    TEST_ASSERT(arena.GetUsedMemory() == 0, "Overflow must not use any memory at AllocArray");
    TEST_ASSERT(huge == nullptr, "Overflow must not return a valid pointer at AllocArray");
}

void TestInvalidAlignment() {
    ArenaAllocator arena(256);
    TEST_ASSERT(arena.Alloc(8, 12) == nullptr, "Non power-of-2 alignment must be rejected");
    TEST_ASSERT(arena.Alloc(8, 0) == nullptr, "Zero alignment must be rejected");
    TEST_ASSERT(arena.GetUsedMemory() == 0, "Rejected alignment must not use memory");
}

int main() {
    std::cout << "Running Unit Tests...\n";

    TestAlignment();
    TestOutOfMemory();
    TestReset();
    TestArrayAllocation();
    TestTriviallyDestructibleConstraint();
    TestAsanPoisoning();
    TestOverflowAlloc();
    TestOverflowAllocArray();
    TestInvalidAlignment();

    if (g_failedTests > 0) {
        std::cerr << g_failedTests << " test assertion(s) FAILED!\n";
        return 1;
    }

    std::cout << "All Tests Passed!\n";
    return 0;
}