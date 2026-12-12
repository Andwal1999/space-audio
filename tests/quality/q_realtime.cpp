// Quality suite, part 4: real-time safety of the convolver (the only engine code on the audio thread).
// This executable replaces the global operator new/delete to count heap operations made by the
// audio-thread code while a flag is set; any allocation or free during process() fails the test.
#include "space/core/Random.h"
#include "space/render/Convolver.h"
#include "catch_amalgamated.hpp"
#include <atomic>
#include <cstdlib>
#include <new>

namespace {
thread_local bool tracking = false;
std::atomic<long> heapOps{0};
} // namespace

void* operator new(std::size_t n) {
    if (tracking) ++heapOps;
    if (void* p = std::malloc(n ? n : 1)) return p;
    throw std::bad_alloc();
}
void* operator new[](std::size_t n) { return operator new(n); }
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { if (tracking) ++heapOps; return std::malloc(n ? n : 1); }
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { if (tracking) ++heapOps; return std::malloc(n ? n : 1); }
void operator delete(void* p) noexcept { if (p && tracking) ++heapOps; std::free(p); }
void operator delete[](void* p) noexcept { if (p && tracking) ++heapOps; std::free(p); }
void operator delete(void* p, std::size_t) noexcept { operator delete(p); }
void operator delete[](void* p, std::size_t) noexcept { if (p && tracking) ++heapOps; std::free(p); }

TEST_CASE("Convolver::process never touches the heap", "[quality][realtime]") {
    space::Random rng(1);
    std::vector<float> ir(200000);
    for (auto& v : ir) v = static_cast<float>(2.0 * rng.uniform() - 1.0) * 0.01f;
    space::render::Convolver conv(ir, 128, 4096);
    std::vector<float> x(4096), y(4096);
    long ops = 0;
    for (int host : {32, 64, 128, 256, 512, 1024, 2048, 1, 333, 4096}) {
        for (int k = 0; k < 200; ++k) {
            for (int i = 0; i < host; ++i) x[i] = static_cast<float>(2.0 * rng.uniform() - 1.0);
            heapOps = 0;
            tracking = true;
            conv.process(x.data(), y.data(), host);
            tracking = false;
            ops += heapOps.load();
        }
        tracking = true;
        conv.reset();
        tracking = false;
        ops += heapOps.load();
    }
    REQUIRE(ops == 0);
}

TEST_CASE("The allocation counter itself works", "[quality][realtime]") {
    heapOps = 0;
    tracking = true;
    auto* p = new std::vector<int>(100);
    delete p;
    tracking = false;
    REQUIRE(heapOps.load() >= 2);
}
