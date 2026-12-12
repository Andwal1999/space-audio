#include "space/acoustics/Analysis.h"
#include "space/acoustics/ImageSource.h"
#include "space/acoustics/LateSynthesis.h"
#include "space/acoustics/ModalModel.h"
#include "space/acoustics/Simulator.h"
#include "space/core/BandFilterBank.h"
#include "space/core/FFT.h"
#include "catch_amalgamated.hpp"
#include <cmath>
#include <complex>

using namespace space;
using Catch::Approx;

// Stage 5: wave (modal) model and its coupling to the geometric model. Analytic references:
// rigid-wall eigenfrequencies f = c/2 sqrt(sum (n_i/L_i)^2), nodal planes, reciprocity, Morse damping, and the
// exact equivalence of the mode sum and the image-source sum in a rigid room.

namespace {

ShoeboxRoom uniformRoom(Vec3 size, double alpha, double scattering) {
    ShoeboxRoom room;
    room.size = size;
    for (auto& s : room.surfaces) { s.absorption = filledBands(alpha); s.scattering = filledBands(scattering); }
    return room;
}

double relativeErrorDb(const std::vector<double>& a, const std::vector<double>& ref, std::size_t n1) {
    double e = 0, r = 0;
    for (std::size_t i = 0; i < n1; ++i) { e += (a[i] - ref[i]) * (a[i] - ref[i]); r += ref[i] * ref[i]; }
    return 10.0 * std::log10(e / r);
}

// |X(f)| of x by direct DFT at one frequency.
double magnitudeAt(const std::vector<double>& x, double fs, double f) {
    std::complex<double> acc(0.0, 0.0);
    const double w = 2.0 * constants::pi * f / fs;
    for (std::size_t i = 0; i < x.size(); ++i) acc += x[i] * std::polar(1.0, -w * static_cast<double>(i));
    return std::abs(acc);
}

double peakFrequency(const std::vector<double>& x, double fs, double f0, double f1, double step) {
    double best = f0, bestMag = -1.0;
    for (double f = f0; f <= f1; f += step) {
        const double m = magnitudeAt(x, fs, f);
        if (m > bestMag) { bestMag = m; best = f; }
    }
    return best;
}

} // namespace

TEST_CASE("Crossover parts sum to one") {
    const Crossover xo{120.0, 0.5};
    for (double f : {1.0, 50.0, 100.0, 120.0, 130.0, 142.0, 1000.0}) REQUIRE(xo.low(f) + xo.high(f) == Approx(1.0));
    REQUIRE(xo.low(100.0) > 0.5);
    REQUIRE(xo.low(xo.lowPassEdgeHz() * 1.0001) == 0.0);
    REQUIRE(xo.low(120.0) == Approx(0.5));
}

TEST_CASE("Mode damping: oblique modes decay as Eyring, axial modes more slowly, scattering equalises") {
    const auto med = computeMedium(MediumState{});
    const double c = med.speedOfSound.value;
    const double alpha = 0.2;
    const auto room = uniformRoom({8.0, 6.0, 4.0}, alpha, 0.0);
    const double V = room.volume();
    const double a = -std::log(1.0 - alpha);
    const auto modes = dampedShoeboxModes(room, med, 120.0);
    bool sawAxial = false, sawOblique = false;
    for (const auto& m : modes) {
        const double air = 0.5 * c * med.attenuationDbPerMAt(m.mode.frequencyHz) / 4.342944819032518;
        double expected = 0.0;
        const int n[3] = {m.mode.nx, m.mode.ny, m.mode.nz};
        for (int w = 0; w < 6; ++w) expected += a * room.surfaceArea(w) * (n[w / 2] ? 1.0 : 0.5);
        expected = c / (8.0 * V) * expected + air;
        REQUIRE(m.dampingPerS == Approx(expected).epsilon(1e-12));
        if (m.mode.kind == ModeKind::Oblique) {
            sawOblique = true;
            // Oblique: the Eyring decay (with air absorption at the mode frequency).
            const double eyring = c / (8.0 * V) * a * room.totalSurfaceArea() + air;
            REQUIRE(m.dampingPerS == Approx(eyring).epsilon(1e-12));
        }
        if (m.mode.kind == ModeKind::Axial) {
            sawAxial = true;
            REQUIRE(m.t60S() > 1.3 * 6.907755 / (c / (8.0 * V) * a * room.totalSurfaceArea() + air));
        }
    }
    REQUIRE(sawAxial);
    REQUIRE(sawOblique);
    // Fully scattering walls: every mode decays at the diffuse rate.
    const auto diffuse = uniformRoom({8.0, 6.0, 4.0}, alpha, 1.0);
    for (const auto& m : dampedShoeboxModes(diffuse, med, 80.0)) {
        const double air = 0.5 * c * med.attenuationDbPerMAt(m.mode.frequencyHz) / 4.342944819032518;
        REQUIRE(m.dampingPerS == Approx(c / (8.0 * V) * a * diffuse.totalSurfaceArea() + air).epsilon(1e-12));
    }
}

TEST_CASE("Mode sum equals the image-source sum in a rigid room (low-passed)") {
    // In a rigid box both methods are exact solutions of the same problem. The image-source method also
    // contains the (0,0,0) mode: a monopole pumping volume into a closed box raises the static pressure
    // linearly in time. Real sources inject no net volume, so the engine leaves that mode out; here it is
    // added to the mode sum for the comparison.
    const auto room = uniformRoom({5.0, 4.0, 3.0}, 0.0, 0.0);
    const auto med = computeMedium(MediumState{});
    const double fs = 48000;
    const auto n = static_cast<std::size_t>(0.25 * fs);
    const Vec3 src{1.2, 1.1, 1.3};
    const std::vector<Vec3> rcv{{3.7, 2.9, 1.7}, {1.7, 1.3, 1.4}};
    const Crossover xo{150.0, 0.5};
    auto modes = dampedShoeboxModes(room, med, 3.0 * xo.lowPassEdgeHz());
    modes.insert(modes.begin(), DampedMode{RoomMode{0, 0, 0, 1e-4, ModeKind::Axial}, 0.0});
    auto modal = renderModalLowpass(modes, room, med, src, rcv, fs, n, xo);
    // The pressure ramp of the (0,0,0) mode is far louder than the rest; it is removed from both sides so
    // the comparison measures the oscillating modes.
    const auto ramp = renderModalLowpass({modes.front()}, room, med, src, rcv, fs, n, xo);
    for (std::size_t r = 0; r < rcv.size(); ++r)
        for (std::size_t i = 0; i < n; ++i) modal[r][i] -= ramp[r][i];
    // Image sources up to order 30 cover every path for the first 0.1 s in this room.
    const std::size_t compare = static_cast<std::size_t>(0.1 * fs);
    for (std::size_t r = 0; r < rcv.size(); ++r) {
        const auto ir = renderArrivals(computeImageSources(room, med, src, rcv[r], 30), fs, n);
        const auto hp = highPass(ir, fs, xo);
        std::vector<double> lp(n);
        for (std::size_t i = 0; i < n; ++i) lp[i] = ir[i] - hp[i] - ramp[r][i];
        const double d = (rcv[r] - src).length();
        const double err = relativeErrorDb(modal[r], lp, compare);
        INFO("distance " << d << " m, error " << err << " dB");
        // The truncated mode sum misses the off-resonance response of modes above 3x the crossover; this
        // matters most close to the source.
        REQUIRE(err < (d > 2.0 ? -38.0 : -28.0));
    }
}

TEST_CASE("Mode frequencies follow the analytic solution and the speed of sound of the gas") {
    const auto room = uniformRoom({7.0, 3.0, 2.3}, 0.05, 0.0);
    const double fs = 8000;
    const auto n = static_cast<std::size_t>(2.0 * fs);
    const Crossover xo{60.0, 0.5};
    // Source and receiver near opposite end walls, on the y and z nodal planes of the first transverse modes.
    const Vec3 src{0.3, 1.5, 1.15};
    const std::vector<Vec3> rcv{{6.7, 1.5, 1.15}};
    for (Gas g : {Gas::Air, Gas::Helium}) {
        const auto med = computeMedium(MediumState::pure(g));
        const double c = med.speedOfSound.value;
        const double f100 = c / (2.0 * room.size.x);
        const auto modes = dampedShoeboxModes(room, med, 400.0);
        const auto h = renderModalLowpass(modes, room, med, src, rcv, fs, n, Crossover{3.5 * f100, 0.5});
        const double peak = peakFrequency(h[0], fs, 0.7 * f100, 1.3 * f100, 0.02);
        INFO("gas " << static_cast<int>(g) << " c=" << c << " analytic f(1,0,0)=" << f100 << " peak=" << peak);
        REQUIRE(peak == Approx(f100).margin(0.05));
        const double f200 = 2.0 * f100;
        REQUIRE(peakFrequency(h[0], fs, 0.85 * f200, 1.15 * f200, 0.02) == Approx(f200).margin(0.08));
    }
    (void)xo;
}

TEST_CASE("A receiver on a nodal plane does not hear that mode; source and receiver are reciprocal") {
    const auto room = uniformRoom({7.0, 3.0, 2.3}, 0.05, 0.0);
    const auto med = computeMedium(MediumState{});
    const double fs = 8000;
    const auto n = static_cast<std::size_t>(2.0 * fs);
    const double f100 = med.speedOfSound.value / (2.0 * room.size.x);
    const Crossover xo{3.5 * f100, 0.5};
    const auto modes = dampedShoeboxModes(room, med, 400.0);
    const Vec3 src{0.4, 0.7, 0.5};
    const std::vector<Vec3> rcv{{3.5, 1.1, 0.8}, {6.2, 1.1, 0.8}}; // x = L/2 is the nodal plane of (1,0,0)
    const auto h = renderModalLowpass(modes, room, med, src, rcv, fs, n, xo);
    const double atNode = magnitudeAt(h[0], fs, f100), offNode = magnitudeAt(h[1], fs, f100);
    INFO("node " << atNode << " off-node " << offNode);
    REQUIRE(20.0 * std::log10(atNode / offNode) < -20.0);

    const auto back = renderModalLowpass(modes, room, med, rcv[1], {src}, fs, n, xo);
    double diff = 0, ref = 0;
    for (std::size_t i = 0; i < n; ++i) { diff += std::pow(back[0][i] - h[1][i], 2); ref += h[1][i] * h[1][i]; }
    REQUIRE(diff < 1e-20 * ref);
}

TEST_CASE("Hybrid model: no double counting, no change of timbre across the crossover") {
    // Diffuse room where both models describe the same field. Spatially averaged octave-band energy of the
    // hybrid IR must match the geometric-only IR. Single positions differ (modal peaks and dips are real),
    // so eight receivers are averaged.
    SceneDesc s;
    s.room = uniformRoom({9.0, 7.0, 4.0}, 0.15, 0.7);
    s.source.position = {2.1, 2.3, 1.4};
    s.receivers.clear();
    for (int i = 0; i < 8; ++i)
        s.receivers.push_back({"r" + std::to_string(i), {4.0 + 0.55 * i, 1.5 + 0.6 * i, 1.0 + 0.25 * (i % 4)}});
    s.simulation.rayCount = 20000;
    s.simulation.crossoverHz = 180.0;
    const auto hybrid = simulate(s);
    s.simulation.waveModel = false;
    const auto geometric = simulate(s);
    REQUIRE(hybrid.crossoverHz == 180.0);
    REQUIRE(geometric.crossoverHz == 0.0);
    REQUIRE(geometric.receivers[0].modal.empty());

    BandArray eh{}, eg{};
    for (std::size_t r = 0; r < s.receivers.size(); ++r) {
        const auto bh = BandFilterBank::split(hybrid.receivers[r].ir, s.sampleRate, BandFilterBank::kAnalysisTransition);
        const auto bg = BandFilterBank::split(geometric.receivers[r].ir, s.sampleRate, BandFilterBank::kAnalysisTransition);
        for (std::size_t b = 0; b < kNumBands; ++b) {
            for (double v : bh[b]) eh[b] += v * v;
            for (double v : bg[b]) eg[b] += v * v;
        }
    }
    for (std::size_t b = 1; b <= 5; ++b) {
        const double db = 10.0 * std::log10(eh[b] / eg[b]);
        INFO("band " << kBandNames[b] << " hybrid - geometric = " << db << " dB");
        // Above the crossover the geometric part is untouched; at and below it the mode sum takes over.
        REQUIRE(std::abs(db) < (b >= 4 ? 0.05 : 1.5));
    }
}

TEST_CASE("Late tail: neighbouring bands with very different decays do not inflate each other's T30") {
    // Air absorption makes 8 and 16 kHz decay much faster than 4 kHz. Before stage 5 the 0.5-octave synthesis
    // crossover let the slow 4 kHz tail into the 8 kHz band (+27 % T30) and 8 kHz into 16 kHz (+48 %).
    const double fs = 48000, T = 4.0;
    const BandArray t60{3, 3, 3, 3, 3, 3, 2.7, 1.2, 0.45};
    EnergyHistogram h;
    h.bins.resize(static_cast<std::size_t>(T / h.binWidthS));
    for (std::size_t i = 0; i < h.bins.size(); ++i)
        for (std::size_t b = 0; b < kNumBands; ++b)
            h.bins[i][b] = 1e-3 * std::exp(-13.815510557964274 * static_cast<double>(i) * h.binWidthS / t60[b]);
    const auto ir = synthesizeLate(h, fs, static_cast<std::size_t>(T * fs), 2000.0, 343.0, 1);
    const auto d = analyseDecay(ir, fs);
    for (std::size_t b = 0; b < kNumBands; ++b) {
        INFO("band " << kBandNames[b] << " target " << t60[b] << " T30 " << d[b].t30S);
        // What remains comes from the skirts of the octave analysis filters themselves (a real octave-band
        // measurement of such a decay shows the same).
        REQUIRE(d[b].t30S < t60[b] * (b == 8 ? 1.25 : 1.15));
        REQUIRE(d[b].t30S > t60[b] * 0.95);
    }
}

TEST_CASE("Late tail decays without steps in a non-diffuse hall") {
    // 24 x 16 x 9 m, smooth hard walls and an absorbing ceiling: sound running parallel to the ceiling lives
    // much longer than the rest (double-slope decay, EDT well below T30, as in real rooms of this kind).
    // Few long-lived rays then carry the late energy; their isolated hits used to show up as steps of
    // 5-10 dB in the energy decay curve.
    SceneDesc s;
    s.room.size = {24.0, 16.0, 9.0};
    const BandArray walls{0.15, 0.15, 0.10, 0.06, 0.04, 0.04, 0.05, 0.05, 0.05};
    const BandArray floor{0.10, 0.10, 0.07, 0.06, 0.06, 0.06, 0.06, 0.06, 0.06};
    const BandArray ceiling{0.49, 0.49, 0.53, 0.53, 0.75, 0.92, 0.99, 0.99, 0.99};
    for (int k = 0; k < 6; ++k) {
        s.room.surfaces[k].absorption = k < 4 ? walls : (k == 4 ? floor : ceiling);
        s.room.surfaces[k].scattering = filledBands(0.05);
    }
    s.source.position = {6.0, 8.0, 4.05};
    s.receivers = {ReceiverDesc{"L", {16.8, 8.2, 4.05}}};
    s.simulation.rayCount = 30000;
    const auto r = simulate(s);
    const auto bands = BandFilterBank::split(r.receivers[0].ir, s.sampleRate, BandFilterBank::kAnalysisTransition);
    for (std::size_t b : {3u, 4u, 5u}) {
        const auto edc = energyDecayCurveDb(bands[b]);
        // Largest deviation of the EDC from its straight-line fit over +-0.2 s, between -5 and -50 dB.
        const auto w = static_cast<std::size_t>(0.2 * s.sampleRate);
        double worst = 0.0;
        for (std::size_t i = w; i + w < edc.size(); i += 240) {
            if (edc[i] > -5.0) continue;
            if (edc[i] < -50.0) break;
            double sx = 0, sy = 0, sxx = 0, sxy = 0, cnt = 0;
            for (std::size_t j = i - w; j <= i + w; j += 48) {
                const double x = static_cast<double>(j) - static_cast<double>(i);
                sx += x; sy += edc[j]; sxx += x * x; sxy += x * edc[j]; ++cnt;
            }
            const double slope = (cnt * sxy - sx * sy) / (cnt * sxx - sx * sx);
            const double fit = (sy - slope * sx) / cnt;
            worst = std::max(worst, std::abs(edc[i] - fit));
        }
        INFO("band " << kBandNames[b] << " largest local deviation " << worst << " dB");
        REQUIRE(worst < 1.0);
    }
}
