#pragma once
#include <cstdint>

namespace space {

/** Small, fast, deterministic PRNG (xoshiro256**). Same seed -> same IR on every platform. */
class Random {
public:
    explicit Random(std::uint64_t seed = 1) { seedWith(seed); }

    void seedWith(std::uint64_t seed) {
        std::uint64_t z = seed;
        for (auto& s : state) { z += 0x9e3779b97f4a7c15ull; s = splitmix(z); }
    }

    std::uint64_t next() {
        const std::uint64_t result = rotl(state[1] * 5, 7) * 9;
        const std::uint64_t t = state[1] << 17;
        state[2] ^= state[0]; state[3] ^= state[1]; state[1] ^= state[2]; state[0] ^= state[3];
        state[2] ^= t; state[3] = rotl(state[3], 45);
        return result;
    }

    /** Uniform in [0, 1). */
    double uniform() { return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0); }

private:
    static std::uint64_t rotl(std::uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
    static std::uint64_t splitmix(std::uint64_t z) {
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        return z ^ (z >> 31);
    }
    std::uint64_t state[4]{};
};

} // namespace space
