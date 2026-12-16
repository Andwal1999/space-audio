#include "space/acoustics/ModalModel.h"
#include "space/acoustics/Analysis.h"
#include "space/core/Constants.h"
#include "space/core/FFT.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <thread>

namespace space {

namespace {

// Random-incidence absorption of a surface at any frequency: linear in log2(f) between band centres,
// constant beyond the outer bands.
double bandInterpolate(const BandArray& v, double f) {
    const double x = std::log2(std::max(f, 1e-3) / 1000.0) + 4.0; // band index axis
    if (x <= 0.0) return v[0];
    if (x >= static_cast<double>(kNumBands - 1)) return v[kNumBands - 1];
    const auto i = static_cast<std::size_t>(x);
    const double t = x - static_cast<double>(i);
    return (1.0 - t) * v[i] + t * v[i + 1];
}

} // namespace

double modeDamping(const ShoeboxRoom& room, const MediumProperties& medium, const RoomMode& m) {
    const double c = medium.speedOfSound.value;
    const double V = room.volume();
    const double n[3] = {static_cast<double>(m.nx), static_cast<double>(m.ny), m.zOrder()};
    double sumMode = 0.0, sumDiffuse = 0.0, scatterArea = 0.0;
    for (int w = 0; w < 6; ++w) {
        const auto& surf = room.surfaces[w];
        const double alpha = std::clamp(bandInterpolate(surf.absorption, m.frequencyHz), 0.0, 0.99);
        const double a = -std::log(1.0 - alpha) * room.surfaceArea(w);
        const double eps = n[w / 2] != 0.0 ? 1.0 : 0.5;
        sumMode += a * eps;
        sumDiffuse += a;
        scatterArea += std::clamp(bandInterpolate(surf.scattering, m.frequencyHz), 0.0, 1.0) * room.surfaceArea(w);
    }
    // Scattering surfaces exchange energy between modes, which pulls the slower axial and tangential
    // modes towards the diffuse-field (Eyring) decay. Estimate: blend by the area-weighted scattering
    // coefficient, the same quantity that makes the geometric model diffuse. s = 0 gives the
    // smooth-wall (Morse) result, s = 1 the diffuse decay for every mode.
    const double s = scatterArea / room.totalSurfaceArea();
    const double sum = (1.0 - s) * sumMode + s * sumDiffuse;
    const double mAir = medium.attenuationDbPerMAt(m.frequencyHz) / 4.342944819032518;
    return c / (8.0 * V) * sum + 0.5 * c * mAir;
}

std::vector<DampedMode> dampedShoeboxModes(const ShoeboxRoom& room, const MediumProperties& medium, double fmax) {
    std::vector<DampedMode> out;
    if (!medium.propagates || medium.speedOfSound.value <= 0.0) return out;
    const auto modes = shoeboxModes(room, medium.speedOfSound.value, fmax);
    out.reserve(modes.size());
    for (const auto& m : modes) out.push_back({m, modeDamping(room, medium, m)});
    return out;
}

double modeShape(const ShoeboxRoom& room, const RoomMode& m, const Vec3& p) {
    return std::cos(m.nx * constants::pi * p.x / room.size.x) * std::cos(m.ny * constants::pi * p.y / room.size.y)
         * std::cos(m.zOrder() * constants::pi * p.z / room.size.z);
}

double automaticCrossoverHz(const ShoeboxRoom& room, const MediumProperties& medium) {
    double t60 = 0.0;
    for (std::size_t b = 0; b <= 2; ++b) t60 = std::max(t60, eyringT60(room, medium, b));
    return std::clamp(2.0 * schroederFrequency(t60, room.volume()), 60.0, 250.0);
}

double expectedModeCount(const ShoeboxRoom& room, double c, double f) {
    const double V = room.volume(), S = room.totalSurfaceArea();
    const double L = 4.0 * (room.size.x + room.size.y + room.size.z);
    const double k = f / c;
    return 4.0 * constants::pi * V * k * k * k / 3.0 + constants::pi * S * k * k / 4.0 + L * k / 8.0;
}

namespace {
std::size_t fftSizeFor(std::size_t n) { return nextPowerOfTwo(2 * n + 1); }
} // namespace

double chooseMaxModeHz(const ShoeboxRoom& room, double c, const Crossover& xo, double fs, std::size_t n, std::size_t receivers) {
    const double edge = xo.lowPassEdgeHz();
    const double bins = edge * static_cast<double>(fftSizeFor(n)) / fs + 1.0;
    // Modes up to 1.5x the edge are evaluated at every bin, higher ones on a 514-point grid.
    constexpr double kBudget = 4e7; // (mode, frequency) pairs, ~0.1 s
    const double perPair = 1.0 + 0.25 * static_cast<double>(receivers);
    const double resonant = expectedModeCount(room, c, 1.5 * edge) * bins;
    double f = 3.0 * edge;
    for (double cand = 8.0 * edge; cand > 3.0 * edge; cand *= 0.95)
        if ((resonant + expectedModeCount(room, c, cand) * 514.0) * perPair <= kBudget) { f = cand; break; }
    return f;
}

std::vector<std::vector<double>> renderModalLowpass(const std::vector<DampedMode>& modes, const ShoeboxRoom& room,
                                                    const MediumProperties& medium, const Vec3& src,
                                                    const std::vector<Vec3>& receivers, double fs, std::size_t n,
                                                    const Crossover& xo, int threads) {
    const std::size_t R = receivers.size();
    std::vector<std::vector<double>> out(R, std::vector<double>(n, 0.0));
    if (modes.empty() || n == 0 || !medium.propagates) return out;
    const double c = medium.speedOfSound.value;
    const double V = room.volume();
    const double T = static_cast<double>(n) / fs;
    const std::size_t N = fftSizeFor(n);
    const auto kEdge = std::min(N / 2, static_cast<std::size_t>(std::ceil(xo.lowPassEdgeHz() * static_cast<double>(N) / fs)));
    using cd = std::complex<double>;

    // Per mode: poles s = -delta +- i w_d, exp(s T), and the per-receiver amplitude
    // A_r = 4 pi c^2 eps_n psi_n(src) psi_n(r) / V  (eps_n = 1 / normalisation = 2^(non-zero indices)).
    const std::size_t M = modes.size();
    std::vector<double> delta(M), wd(M);
    std::vector<cd> eP(M), eM(M);
    std::vector<char> ringsPastEnd(M); // exp(-delta T) not negligible: the truncation term matters
    std::vector<double> amp(M * R);
    for (std::size_t i = 0; i < M; ++i) {
        const auto& m = modes[i].mode;
        const double wn = 2.0 * constants::pi * m.frequencyHz;
        // Keep the mode underdamped: only reached with almost fully absorbing walls at the lowest modes.
        const double d = std::min(modes[i].dampingPerS, 0.9 * wn);
        delta[i] = d;
        wd[i] = std::sqrt(wn * wn - d * d);
        eP[i] = std::exp(cd(-d * T, wd[i] * T));
        eM[i] = std::exp(cd(-d * T, -wd[i] * T));
        ringsPastEnd[i] = d * T < 14.0; // e^{-14} ~ -120 dB
        const int nonZero = (m.nx != 0) + (m.ny != 0) + (m.zOrder() != 0.0);
        const double eps = static_cast<double>(1 << nonZero);
        const double ps = modeShape(room, m, src);
        for (std::size_t r = 0; r < R; ++r)
            amp[i * R + r] = 4.0 * constants::pi * c * c * eps * ps * modeShape(room, m, receivers[r]) / V;
    }

    // Spectrum of h(t) = sum A e^{-delta t} sin(w_d t) / w_d on [0, T]:
    //   H(w) = A / (2 i w_d) [ (1 - e^{s+ T} e^{-i w T}) / (i w - s+) - (1 - e^{s- T} e^{-i w T}) / (i w - s-) ]
    //        = S1(w) - e^{-i w T} S2(w),
    // sampled with the image-source convention (a Dirac of weight w is one sample of value w), the DFT of the
    // samples is H(w_k) (band-limited by the low-pass mask).
    // Modes resonating near or below the low-pass edge are evaluated at every FFT bin. Modes well above it
    // only contribute their smooth off-resonance response there: S1 and S2 of those are evaluated on a
    // coarse grid and interpolated (the fast factor e^{-i w T} is applied exactly).
    const double edge = xo.lowPassEdgeHz();
    const double wSplit = 2.0 * constants::pi * 1.5 * edge;
    std::size_t split = 0;
    while (split < M && 2.0 * constants::pi * modes[split].mode.frequencyHz <= wSplit) ++split;

    // Adds the contribution of modes [i0, i1) at angular frequency w to s1 (and s2 when given), per receiver.
    auto accumulate = [&](std::size_t i0, std::size_t i1, double w, cd* s1, cd* s2) {
        for (std::size_t i = i0; i < i1; ++i) {
            // 1 / (delta + i (w -+ w_d)) written out (std::complex division is slow and checks for inf).
            const double aP = w - wd[i], aM = w + wd[i], dd = delta[i];
            const double nP = 1.0 / (dd * dd + aP * aP), nM = 1.0 / (dd * dd + aM * aM);
            const cd invP(dd * nP, -aP * nP), invM(dd * nM, -aM * nM);
            // Common factor 1 / (2 i w_d) = -i / (2 w_d).
            const cd k1 = cd(0.0, -0.5 / wd[i]);
            const cd b1 = k1 * (invP - invM);
            const double* a = &amp[i * R];
            for (std::size_t r = 0; r < R; ++r) s1[r] += a[r] * b1;
            if (s2 && ringsPastEnd[i]) {
                const cd b2 = k1 * (eP[i] * invP - eM[i] * invM);
                for (std::size_t r = 0; r < R; ++r) s2[r] += a[r] * b2;
            }
        }
    };

    // Coarse grid for the high modes: spacing edge / 512, from 0 to the edge.
    constexpr std::size_t kGrid = 512;
    const double dw = 2.0 * constants::pi * edge / static_cast<double>(kGrid);
    std::vector<cd> g1((kGrid + 2) * R, cd(0.0, 0.0)), g2((kGrid + 2) * R, cd(0.0, 0.0));

    std::vector<std::vector<cd>> spec(R, std::vector<cd>(N, cd(0.0, 0.0)));
    const std::size_t numBins = kEdge + 1;
    auto gridWork = [&](std::size_t j0, std::size_t j1) {
        for (std::size_t j = j0; j < j1; ++j) accumulate(split, M, static_cast<double>(j) * dw, &g1[j * R], &g2[j * R]);
    };
    auto binWork = [&](std::size_t k0, std::size_t k1) {
        std::vector<cd> s1(R), s2(R);
        for (std::size_t k = k0; k < k1; ++k) {
            const double f = static_cast<double>(k) * fs / static_cast<double>(N);
            const double g = xo.low(f);
            if (g <= 0.0) continue;
            const double w = 2.0 * constants::pi * f;
            std::fill(s1.begin(), s1.end(), cd(0.0, 0.0));
            std::fill(s2.begin(), s2.end(), cd(0.0, 0.0));
            accumulate(0, split, w, s1.data(), s2.data());
            if (split < M) {
                const double pos = w / dw;
                const auto j = std::min(static_cast<std::size_t>(pos), kGrid);
                const double t = pos - static_cast<double>(j);
                for (std::size_t r = 0; r < R; ++r) {
                    s1[r] += (1.0 - t) * g1[j * R + r] + t * g1[(j + 1) * R + r];
                    s2[r] += (1.0 - t) * g2[j * R + r] + t * g2[(j + 1) * R + r];
                }
            }
            const cd z = std::exp(cd(0.0, -w * T));
            for (std::size_t r = 0; r < R; ++r) spec[r][k] = g * (s1[r] - z * s2[r]);
        }
    };
    int nt = threads > 0 ? threads : static_cast<int>(std::thread::hardware_concurrency());
    nt = std::clamp(nt, 1, 64);
    auto parallel = [&](auto&& fn, std::size_t count) {
        if (nt == 1 || count < 64) { fn(std::size_t{0}, count); return; }
        std::vector<std::thread> pool;
        const std::size_t step = (count + static_cast<std::size_t>(nt) - 1) / static_cast<std::size_t>(nt);
        for (std::size_t k0 = step; k0 < count; k0 += step) pool.emplace_back([&fn, k0, step, count] { fn(k0, std::min(count, k0 + step)); });
        fn(std::size_t{0}, std::min(count, step));
        for (auto& t : pool) t.join();
    };
    if (split < M) parallel(gridWork, kGrid + 2);
    parallel(binWork, numBins);

    for (std::size_t r = 0; r < R; ++r) {
        auto& X = spec[r];
        X[0] = cd(X[0].real(), 0.0);
        for (std::size_t k = 1; k <= kEdge && k < N / 2; ++k) X[N - k] = std::conj(X[k]);
        fft(X, true);
        for (std::size_t j = 0; j < n; ++j) out[r][j] = X[j].real();
    }
    return out;
}

std::vector<double> highPass(const std::vector<double>& x, double fs, const Crossover& xo) {
    if (x.empty()) return x;
    const std::size_t N = fftSizeFor(x.size());
    std::vector<std::complex<double>> X(N);
    for (std::size_t i = 0; i < x.size(); ++i) X[i] = x[i];
    fft(X, false);
    for (std::size_t k = 0; k <= N / 2; ++k) {
        const double g = xo.high(static_cast<double>(k) * fs / static_cast<double>(N));
        X[k] *= g;
        if (k != 0 && k != N / 2) X[N - k] *= g;
    }
    fft(X, true);
    std::vector<double> y(x.size());
    for (std::size_t i = 0; i < x.size(); ++i) y[i] = X[i].real();
    return y;
}

} // namespace space
