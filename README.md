# High-Performance Arena Allocator

![Language](https://img.shields.io/badge/language-C%2B%2B20-blue.svg)
![License](https://img.shields.io/badge/license-MIT-green.svg)
![Architecture](https://img.shields.io/badge/architecture-header--only-orange.svg)
![Sanitizer](https://img.shields.io/badge/ASan-integrated-brightgreen.svg)
![CI](https://github.com/FurkanKirat/arena-allocator/actions/workflows/ci.yml/badge.svg)

A lightweight, **header-only** linear memory allocator designed for **game engines** and **high-performance real-time systems**. It provides **O(1)** allocation time, enforces compile-time type safety via **C++20 concepts**, and integrates **AddressSanitizer (ASan) manual memory poisoning** to catch buffer overflows and use-after-reset bugs during development.

Achieves **~25.3x speedup** compared to standard `new`/`delete` operations by eliminating heap fragmentation and allocation overhead.

---

## 🚀 Performance Benchmarks

Benchmarks were conducted allocating **1,000,000 objects** (16 bytes each) across 10 iterations (after warm-up).

| Allocator Type              | Average Time (ms) | Relative Speed    |
|:----------------------------|:------------------|:------------------|
| **Standard `new`/`delete`** | 39.52 ms          | 1x (Baseline)     |
| **Arena Allocator**         | **1.56 ms**       | **~25.3x Faster** |

*> Tested on Intel i7-13650HX with MSVC Release (`/O2`) optimization.*

### Why is it faster?
- **Full Inlining:** Being header-only allows the compiler to aggressively inline critical paths (`Alloc`, `Reset`), removing function call overhead.
- **Bitwise Alignment:** Uses bitwise `AND` (`&`) operations instead of modulo (`%`) for power-of-2 alignment calculations.
- **No Kernel Switches:** Allocates one large block upfront; subsequent allocations are pure pointer arithmetic (zero OS syscalls).
- **Cache Locality:** Objects are packed contiguously, dramatically reducing CPU cache misses.

### 📊 Benchmark Results

```mermaid
xychart-beta
    title "Allocation Time for 1M Objects (ms - Lower is Better)"
    x-axis ["Standard new/delete", "Arena Allocator"]
    y-axis "Time (ms)" 0 --> 45
    bar [39.52, 1.56]
```

---

## 📦 Features

- **Header-Only:** Single-file integration (`include/arena_allocator.h`) with zero external dependencies.
- **Compile-Time Safety (C++20 Concepts):** Enforces `std::is_trivially_destructible_v<T>` on `New`, `AllocArray`, and `NewArray` at compile time—preventing silent resource leaks from non-trivial RAII types.
- **AddressSanitizer (ASan) Integration:** Automatically poisons unused regions, alignment padding bytes, and rewound marker ranges (`Reset` / `ResetToMarker`) when compiled with ASan, with **zero overhead** in Release builds.
- **Rich Allocation API:** Supports raw aligned allocations (`Alloc`), uninitialized arrays (`AllocArray`), and default/parameterized object construction (`New`, `NewArray`).
- **RAII & Move Semantics:** Safely manages underlying memory ownership (`move constructor/assignment`) while deleting copy operations to prevent double-free bugs.

---

## 🔌 Integration

### Option 1: Direct Include (Easiest)

1. Copy `include/arena_allocator.h` to your project's include folder.
2. Include it in your code:

```cpp
#include "arena_allocator.h"
```

### Option 2: CMake (Recommended)

Include this repository in your CMake project using `add_subdirectory`:

```cmake
add_subdirectory(arena-allocator)
target_link_libraries(YourGame PRIVATE arena_lib)
```

---

## 🛠️ Usage

### 1. Basic Allocation

```cpp
#include "arena_allocator.h"

struct Player {
    int hp, xp;
    Player(int h, int x) : hp(h), xp(x) {}
};

int main() {
    // 1. Initialize Arena with 1 MB capacity
    ArenaAllocator arena(1024 * 1024);

    // 2. Allocate and construct objects contiguously in memory
    Player* p1 = arena.New<Player>(100, 50);
    Player* p2 = arena.New<Player>(90, 20);

    // 3. Reset (O(1) instant deallocation)
    // Rewinds offset to 0 and re-poisons the buffer under ASan.
    arena.Reset();
    
    return 0;
}
```

### 2. Array Allocation (`AllocArray` vs `NewArray`)

```cpp
// Uninitialized raw array (O(1) - constructors NOT called, ideal for buffers)
int* rawBuffer = arena.AllocArray<int>(50);
rawBuffer[0] = 42;

// Default-constructed array (calls T() for each element)
int* zeroedNumbers = arena.NewArray<int>(50);

// Parameterized construction (constructs every element with given arguments)
Player* squad = arena.NewArray<Player>(4, 100, 0);
```

### 3. Marker System (Scope-Based Rollback)

```cpp
// Save current position
auto marker = arena.GetMarker();

// ... Temporary allocations for a sub-system ...
int* tempData = arena.NewArray<int>(256);

// Rollback memory to the marker state (re-poisons rolled-back region under ASan)
arena.ResetToMarker(marker);
```

### 4. Memory Tracking

```cpp
size_t used  = arena.GetUsedMemory();
size_t total = arena.GetTotalSize();
float usage  = arena.GetUsageRatio(); // 0.0f to 1.0f

if (usage > 0.9f) {
    // Arena is 90% full
}
```

---

## 🎮 Real-World Use Case: Game Loop

```cpp
class GameEngine {
    ArenaAllocator frameArena;

public:
    GameEngine() : frameArena(2 * 1024 * 1024) {} // 2 MB per frame

    void UpdateFrame() {
        // 1. Allocate temporary data for this frame
        Particle* particles = frameArena.AllocArray<Particle>(10000);
        RaycastHit* hits    = frameArena.New<RaycastHit>();
        
        // ... process frame logic ...
        
        // 2. End of frame: Instant cleanup of ALL frame data
        frameArena.Reset();
    }
};
```

---

## ✅ When to Use / ❌ When Not to Use

| ✅ Ideal Use Cases | ❌ Not Suitable For |
| --- | --- |
| Per-frame game engine allocations | Long-lived objects with mixed lifetimes |
| Temporary simulation / physics data | Objects requiring deterministic destruction |
| Transient ECS-style data | RAII-heavy resource ownership (files, mutex) |
| Short-lived compiler phases (parsing pass) | Incremental / selective object freeing |
| Scratch memory for algorithms | Streaming buffers with wrap-around logic |

---

## ⚠️ Compile-Time Safety & Lifetime Rules

- `Reset()` and `ResetToMarker()` **do NOT call destructors**—memory is reclaimed by rewinding the internal offset.
- **Compile-Time Guard:** Because destructors are skipped, `New`, `AllocArray`, and `NewArray` require `std::is_trivially_destructible_v<T>`. Attempting to allocate types with heap-owning destructors (such as `std::string`, `std::vector`, or `std::map`) will cleanly fail at compile time rather than causing silent memory leaks.
- **Allowed:** `struct Vector3 { float x, y, z; };`
- **Rejected at Compile Time:** `struct Profile { std::string name; };`

---

## 🧠 Memory Layout & ASan Poisoning

```text
[Arena Start] ──────────────────────────────────────────────> [Arena End]
│  Object A  │ Pad │   Object B   │  Object C  │   Unallocated Space   │
│ (Unpoison) │(Psn)│  (Unpoison)  │ (Unpoison) │      (Poisoned)       │
↑            ↑     ↑
│            │     └─ Next aligned allocation
│            └─ Alignment padding (remains poisoned under ASan)
└─ Base address
```

When compiled with `-DENABLE_ASAN=ON`, AddressSanitizer immediately catches:

- **Buffer overflows** into adjacent alignment padding or unallocated space.
- **Use-after-reset** reads/writes on memory rewound via `Reset()` or `ResetToMarker()`.

### Known limitations (ASan mode)
- Redzones add 16 bytes per allocation; capacity and `GetUsedMemory()` differ from Release builds.
- Use-after-reset is only caught until the memory is handed out again: a stale pointer into a
  re-allocated region looks valid (detecting that would need generation-checked handles).

---


## 🔨 Build & Test

### Prerequisites
- **Compiler:** C++20 compatible compiler (GCC 10+, Clang 11+, AppleClang 13+, or MSVC 19.28+)
- **Build System:** CMake 3.21+
- **AddressSanitizer (Optional):** Included with GCC/Clang. On Windows, ensure the **C++ AddressSanitizer** component is installed via the Visual Studio Installer.

### Running Unit & ASan Tests

```bash
# Clone the repository
git clone https://github.com/FurkanKirat/arena-allocator.git
cd arena-allocator

# Configure, build, and run tests with AddressSanitizer enabled
cmake --preset asan
cmake --build --preset asan
ctest --test-dir build/asan -C Debug --output-on-failure
```

*(Note: `ctest` executes both the functional test suite (`unit_tests`) and a negative ASan death test (`asan_detects_neighbor_overflow`) verifying that writes into poisoned alignment padding trigger `AddressSanitizer: use-after-poison`.)*

### Running Release Benchmarks

```bash
cmake --preset release
cmake --build --preset release

./build/release/benchmarks/Release/benchmark.exe  # Windows (MSVC)
./build/release/benchmarks/benchmark            # Linux / macOS
```

---

## 📚 API Reference

| Method | Description |
| --- | --- |
| `Alloc(size, align)` | Allocate raw aligned memory (`align` must be power of 2) |
| `New<T>(args...)` | Construct a trivially destructible object in-place |
| `AllocArray<T>(count)` | Allocate uninitialized contiguous array in O(1) |
| `NewArray<T>(count)` | Allocate and default-construct array elements |
| `NewArray<T>(count, args...)` | Allocate and construct array elements with arguments |
| `Reset()` | Clear entire arena in O(1) |
| `GetMarker()` | Save current allocation offset |
| `ResetToMarker(marker)` | Rewind to a previously saved marker |
| `GetUsedMemory()` | Get currently used bytes |
| `GetTotalSize()` | Get total arena capacity in bytes |
| `GetUsageRatio()` | Get memory usage ratio as float (`0.0f` to `1.0f`) |

---

## 📄 License

This project is licensed under the MIT License - see the [LICENSE](LICENSE) file for details.

## 🙏 Acknowledgments

Inspired by memory management techniques from:

- **Game Engines:** Unity (ECS), Unreal Engine
- **Performance Engineering:** Casey Muratori, Mike Acton (Data-Oriented Design)