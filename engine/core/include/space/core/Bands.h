#pragma once
#include <array>
#include <cmath>
#include <cstddef>

namespace space {

/**
 * Octave bands used across the engine: exact base-2 centres 1000 * 2^k, k = -4..4
 * (nominal 63, 125, 250, 500, 1k, 2k, 4k, 8k, 16k Hz).
 */
inline constexpr std::size_t kNumBands = 9;
using BandArray = std::array<double, kNumBands>;

inline double bandCentreHz(std::size_t b) { return 1000.0 * std::pow(2.0, static_cast<double>(b) - 4.0); }

inline constexpr std::array<const char*, kNumBands> kBandNames = {
    "63", "125", "250", "500", "1k", "2k", "4k", "8k", "16k"};

inline BandArray filledBands(double v) { BandArray a; a.fill(v); return a; }

} // namespace space
