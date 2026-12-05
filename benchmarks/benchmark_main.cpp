#include <chrono>
#include <iostream>
#include <string>
#include <iomanip>
#include <vector>

#include "arena_allocator.h"

struct Particle {
    float x, y, z;
    int id;

    Particle(const float _x, const float _y, const float _z, const int _id)
        : x(_x), y(_y), z(_z), id(_id) {}
};

template <typename Func>
long long MeasureMicroseconds(Func func) {
    const auto start = std::chrono::steady_clock::now();
    func();
    const auto end = std::chrono::steady_clock::now();
    return std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
}

int main() {
    constexpr int ITERATIONS = 1'000'000;
    constexpr int TEST_REPEATS = 10;

    std::cout << "--- BENCHMARK STARTING (Release Mode Recommended) ---\n";
    std::cout << "Object Count: " << ITERATIONS << "\n";
    std::cout << "Object Size : " << sizeof(Particle) << " bytes\n\n";

    volatile long long globalSink = 0;

    // 1. Standard new / delete
    long long stdTotalUs = 0;
    std::vector<Particle*> particles;
    particles.reserve(ITERATIONS);

    for (int i = -1; i < TEST_REPEATS; ++i) { // i == -1: Warm-up
        const long long elapsed = MeasureMicroseconds([&]() {
            long long checkSum = 0;
            for (int j = 0; j < ITERATIONS; ++j) {
                Particle* p = new Particle(1.0f, 2.0f, 3.0f, j);
                particles.push_back(p);
                checkSum += p->id;
            }
            for (auto* p : particles) {
                delete p;
            }
            particles.clear();
            globalSink += checkSum;
        });

        if (i >= 0) stdTotalUs += elapsed;
    }

    // 2. Arena Allocator (Pre-allocated once, reused across frames)
    long long arenaTotalUs = 0;
    const size_t arenaSize = ITERATIONS * (sizeof(Particle) + alignof(Particle)) + 1024;
    ArenaAllocator arena(arenaSize);

    for (int i = -1; i < TEST_REPEATS; ++i) { // i == -1: Warm-up
        const long long elapsed = MeasureMicroseconds([&]() {
            long long checkSum = 0;
            for (int j = 0; j < ITERATIONS; ++j) {
                Particle* p = arena.New<Particle>(1.0f, 2.0f, 3.0f, j);
                checkSum += p->id;
            }
            globalSink += checkSum;
            arena.Reset();
        });

        if (i >= 0) arenaTotalUs += elapsed;
    }

    const double avgStdMs = (static_cast<double>(stdTotalUs) / TEST_REPEATS) / 1000.0;
    const double avgArenaMs = (static_cast<double>(arenaTotalUs) / TEST_REPEATS) / 1000.0;

    std::cout << std::fixed << std::setprecision(3);
    std::cout << "Standard Allocator Avg: " << avgStdMs << " ms\n";
    std::cout << "Arena Allocator Avg   : " << avgArenaMs << " ms\n";

    std::cout << "\n--- RESULTS ---\n";
    if (avgArenaMs > 0.0) {
        std::cout << std::setprecision(2);
        std::cout << "Speedup Factor: " << (avgStdMs / avgArenaMs) << "x FASTER\n";
    }

    return 0;
}