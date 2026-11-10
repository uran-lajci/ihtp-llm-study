// Fixed-work benchmark for the evaluation servers (harness/run_main.sh speed).
//
// The solvers stop on a time limit, so two runs of a solver never do the same work and their
// costs cannot show a small difference in machine speed. This program does a fixed amount of
// work shaped like the solvers' inner loops (random reads and conditional writes in a small
// array, one independent stream per thread) and prints how long it took. Equal times on two
// machines, or alone and next to a second copy, mean equal speed for this kind of code.
//
//   speedcheck <threads> <million steps per thread>
// prints: <seconds> <checksum>      (the checksum depends only on the arguments)
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

static uint64_t work(uint64_t seed, uint64_t steps) {
    std::vector<int32_t> a(1 << 18, 0);               // 1 MB per thread
    uint64_t x = seed * 0x9E3779B97F4A7C15ULL + 1, sum = 0;
    for (uint64_t i = 0; i < steps; i++) {
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;      // xorshift64
        uint32_t j = (x >> 20) & ((1u << 18) - 1), k = (x >> 40) & ((1u << 18) - 1);
        int32_t d = a[j] - a[k] + (int32_t)(x & 7) - 3;
        if (d <= 0 || (x >> 58) < 4) { a[j] -= d / 2; a[k] += 1; sum += j; }   // "accept the move"
        else sum += (uint64_t)d;
    }
    for (int32_t v : a) sum += (uint32_t)v;
    return sum;
}

int main(int argc, char** argv) {
    int threads = argc > 1 ? std::atoi(argv[1]) : 4;
    uint64_t steps = (argc > 2 ? std::strtoull(argv[2], nullptr, 10) : 1000) * 1000000ULL;
    std::vector<uint64_t> res(threads);
    auto t0 = std::chrono::steady_clock::now();
    std::vector<std::thread> pool;
    for (int t = 0; t < threads; t++) pool.emplace_back([&, t] { res[t] = work(t + 1, steps); });
    for (auto& th : pool) th.join();
    double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    uint64_t sum = 0;
    for (uint64_t r : res) sum ^= r;
    std::printf("%.3f %llu\n", s, (unsigned long long)sum);
    return 0;
}
