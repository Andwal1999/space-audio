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

    // Per-band specular amplitude factor of a surface at incidence cos(theta) = u:
    // sqrt((1 - alpha(u)) (1 - s)). In a shoebox every reflection of one image path on the
    // x walls has the same angle, cos = |img.x - rcv.x| / d (same for y and z).
    auto refl = [&](int k, std::size_t b, double u) {
        const auto& s = room.surfaces[k];
        return std::sqrt(std::max(0.0, (1.0 - s.absorptionAt(b, u)) * (1.0 - s.scattering[b])));
    };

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
        const double ux = std::abs(img.x - rcv.x) / d, uy = std::abs(img.y - rcv.y) / d, uz = std::abs(img.z - rcv.z) / d;
        for (std::size_t b = 0; b < kNumBands; ++b) {
            double g = medium.amplitudeFactor(b, d) / dSpread;
            if (hx0) g *= std::pow(refl(0, b, ux), hx0);
            if (hx1) g *= std::pow(refl(1, b, ux), hx1);
            if (hy0) g *= std::pow(refl(2, b, uy), hy0);
            if (hy1) g *= std::pow(refl(3, b, uy), hy1);
            if (hz0) g *= std::pow(refl(4, b, uz), hz0);
            if (hz1) g *= std::pow(refl(5, b, uz), hz1);
            // Pressure-release surfaces (free surface of a liquid) invert the reflected pressure.
            for (int k = 0; k < 6; ++k) {
                const int hits[6] = {hx0, hx1, hy0, hy1, hz0, hz1};
                if (room.surfaces[k].reflectionSign < 0.0 && (hits[k] % 2) == 1) g = -g;
            }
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
    if (arrivals.empty()) return std::vector<double>(length, 0.0);
    // One impulse train per band; the band masks are applied and summed in the frequency domain.
    std::array<std::vector<double>, kNumBands> bands;
    for (std::size_t b = 0; b < kNumBands; ++b) {
        bands[b].assign(length, 0.0);
        for (const auto& a : arrivals) {
            const double pos = a.timeS * fs;
            if (pos >= static_cast<double>(length)) continue;
            addImpulse(bands[b], pos, a.amplitude[b]);
        }
    }
    return BandFilterBank::combineBands(bands, fs);
}

} // namespace space
