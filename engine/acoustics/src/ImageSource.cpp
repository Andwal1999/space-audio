#include "space/acoustics/ImageSource.h"
#include "space/core/BandFilterBank.h"
#include "space/core/Constants.h"
#include <cmath>
#include <algorithm>
#include <cstdlib>

namespace space {

std::vector<Arrival> computeImageSources(const ShoeboxRoom& room, const MediumProperties& medium,
                                         const Vec3& src, const Vec3& rcv, int maxOrder) {
    std::vector<Arrival> out;
    if (!medium.propagates) return out;
    const double c = medium.speedOfSound.value;
    const Vec3 L = room.size;

    // Per-band specular amplitude factor of each surface: sqrt((1-alpha)(1-s)).
    std::array<BandArray, 6> refl{};
    for (int k = 0; k < 6; ++k)
        for (std::size_t b = 0; b < kNumBands; ++b)
            refl[k][b] = std::sqrt((1.0 - room.surfaces[k].absorption[b]) * (1.0 - room.surfaces[k].scattering[b]));

    const int N = maxOrder; // |n| never exceeds the order
    for (int nx = -N; nx <= N; ++nx)
    for (int ny = -N; ny <= N; ++ny)
    for (int nz = -N; nz <= N; ++nz)
    for (int u = 0; u <= 1; ++u)
    for (int v = 0; v <= 1; ++v)
    for (int w = 0; w <= 1; ++w) {
        // Reflection counts on each wall (Allen & Berkley 1979).
        const int hx0 = std::abs(nx - u), hx1 = std::abs(nx);
        const int hy0 = std::abs(ny - v), hy1 = std::abs(ny);
        const int hz0 = std::abs(nz - w), hz1 = std::abs(nz);
        const int order = hx0 + hx1 + hy0 + hy1 + hz0 + hz1;
        if (order > maxOrder) continue;

        const Vec3 img{(1 - 2 * u) * src.x + 2 * nx * L.x,
                       (1 - 2 * v) * src.y + 2 * ny * L.y,
                       (1 - 2 * w) * src.z + 2 * nz * L.z};
        const double d = (img - rcv).length();
        if (d < 1e-9) continue;

        Arrival a;
        a.order = order;
        a.distanceM = d;
        a.timeS = d / c;
        a.imagePosition = img;
        // Point-source spreading 1/d is not meaningful closer than a source's physical size:
        // the level is limited at 0.1 m (+20 dB re 1 m) so a microphone placed on the source cannot explode.
        const double dSpread = std::max(d, 0.1);
        for (std::size_t b = 0; b < kNumBands; ++b) {
            double g = medium.amplitudeFactor(b, d) / dSpread;
            g *= std::pow(refl[0][b], hx0) * std::pow(refl[1][b], hx1) * std::pow(refl[2][b], hy0)
               * std::pow(refl[3][b], hy1) * std::pow(refl[4][b], hz0) * std::pow(refl[5][b], hz1);
            a.amplitude[b] = g;
        }
        out.push_back(a);
    }
    std::sort(out.begin(), out.end(), [](const Arrival& a, const Arrival& b) { return a.timeS < b.timeS; });
    return out;
}

namespace {
constexpr int kHalfTaps = 32; // fractional-delay kernel half length (samples)

double blackman(double x) { // x in [-1, 1]
    const double t = constants::pi * (x + 1.0);
    return 0.42 - 0.5 * std::cos(t) + 0.08 * std::cos(2.0 * t);
}

// Windowed-sinc fractional delay, cutoff slightly below Nyquist to limit kernel ringing.
void addImpulse(std::vector<double>& buf, double pos, double gain) {
    const double cutoff = 0.95;
    const long centre = static_cast<long>(std::floor(pos));
    for (long n = centre - kHalfTaps + 1; n <= centre + kHalfTaps; ++n) {
        if (n < 0 || n >= static_cast<long>(buf.size())) continue;
        const double t = static_cast<double>(n) - pos;
        const double x = t / kHalfTaps;
        if (std::abs(x) >= 1.0) continue;
        const double arg = constants::pi * cutoff * t;
        const double sinc = std::abs(t) < 1e-12 ? 1.0 : std::sin(arg) / arg;
        buf[n] += gain * cutoff * sinc * blackman(x);
    }
}
} // namespace

std::vector<double> renderArrivals(const std::vector<Arrival>& arrivals, double fs, std::size_t length) {
    std::vector<double> out(length, 0.0);
    if (arrivals.empty()) return out;
    // Accumulate one impulse train per band, filter each with its band mask, sum.
    for (std::size_t b = 0; b < kNumBands; ++b) {
        std::vector<double> band(length, 0.0);
        bool any = false;
        for (const auto& a : arrivals) {
            const double pos = a.timeS * fs;
            if (pos >= static_cast<double>(length)) continue;
            addImpulse(band, pos, a.amplitude[b]);
            any = true;
        }
        if (!any) continue;
        const auto filtered = BandFilterBank::filterBand(band, b, fs);
        for (std::size_t i = 0; i < length; ++i) out[i] += filtered[i];
    }
    return out;
}

} // namespace space
