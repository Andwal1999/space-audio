#pragma once
// Shared helpers of the quality test suite (tests/quality). See docs/testing.md.
#include "space/acoustics/Scene.h"
#include "space/core/BandFilterBank.h"
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace space::quality {

/**
 * Records a measured value for the quality report. When the environment variable
 * SPACE_QUALITY_METRICS names a file, one line "group<TAB>name<TAB>value<TAB>limit" is appended,
 * so the report (docs/reports/quality.md) is built from real runs, never written by hand.
 */
inline void metric(const std::string& group, const std::string& name, double value, const std::string& limit = "") {
    static std::mutex m;
    const char* path = std::getenv("SPACE_QUALITY_METRICS");
    if (path == nullptr || *path == 0) return;
    const std::lock_guard<std::mutex> lock(m);
    std::ofstream f(path, std::ios::app);
    f << group << '\t' << name << '\t' << value << '\t' << limit << '\n';
}

inline double db10(double x) { return 10.0 * std::log10(std::max(x, 1e-300)); }

inline double energy(const std::vector<double>& x, std::size_t from = 0, std::size_t to = SIZE_MAX) {
    double e = 0.0;
    for (std::size_t i = from; i < std::min(to, x.size()); ++i) e += x[i] * x[i];
    return e;
}

/** Shoebox room whose six surfaces have the same frequency-independent coefficients. */
inline SceneDesc uniformRoom(Vec3 size, double alpha, double scattering) {
    SceneDesc s;
    s.room.size = size;
    for (auto& w : s.room.surfaces) { w.absorption = filledBands(alpha); w.scattering = filledBands(scattering); }
    s.source.position = {0.27 * size.x, 0.38 * size.y, 0.41 * size.z};
    s.receivers = {ReceiverDesc{"mono", {0.71 * size.x, 0.57 * size.y, 0.47 * size.z}}};
    s.medium.relativeHumidityPercent = 50.0;
    return s;
}

/** Index of the largest |x| in [from, to). */
inline std::size_t argMaxAbs(const std::vector<double>& x, std::size_t from = 0, std::size_t to = SIZE_MAX) {
    std::size_t best = from;
    for (std::size_t i = from; i < std::min(to, x.size()); ++i) if (std::abs(x[i]) > std::abs(x[best])) best = i;
    return best;
}

/** Normalised echo density (Abel & Huang 2006) of x around sample i, window w samples. 1 = Gaussian noise. */
inline double echoDensity(const std::vector<double>& x, std::size_t centre, std::size_t w) {
    const std::size_t a = centre > w / 2 ? centre - w / 2 : 0, b = std::min(x.size(), a + w);
    double s2 = 0.0;
    for (std::size_t i = a; i < b; ++i) s2 += x[i] * x[i];
    const double sd = std::sqrt(s2 / static_cast<double>(b - a));
    if (sd <= 0.0) return 0.0;
    std::size_t outside = 0;
    for (std::size_t i = a; i < b; ++i) if (std::abs(x[i]) > sd) ++outside;
    return static_cast<double>(outside) / static_cast<double>(b - a) / 0.3173105078629141; // erfc(1/sqrt 2)
}

} // namespace space::quality
