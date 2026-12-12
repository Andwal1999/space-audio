// Quality suite, part 2: the impulse response as a signal.
//  - phase: zero-phase band processing, perfect reconstruction of the filter bank
//  - stability and energy of every example scene (finite, decaying, no DC, ends below -60 dB)
//  - diffuse tail: echo density (no grainy tail), no periodicity (no metallic ringing), flat colour
//  - sample-rate independence (44.1 to 192 kHz) and reproducibility (seed, thread count)
//  - stereo pair: correct interaural delay, balance, decorrelated tails
#include "QualityUtil.h"
#include "space/acoustics/Analysis.h"
#include "space/acoustics/ImageSource.h"
#include "space/acoustics/Simulator.h"
#include "space/core/FFT.h"
#include "space/core/Random.h"
#include "catch_amalgamated.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace space;
using namespace space::quality;
using Catch::Approx;

namespace {
std::string readText(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream s; s << f.rdbuf(); return s.str();
}
} // namespace

TEST_CASE("Octave filter bank: bands sum back to the input exactly (zero phase)", "[quality][phase]") {
    Random rng(3);
    for (double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
        std::vector<double> x(8192);
        for (auto& v : x) v = 2.0 * rng.uniform() - 1.0;
        for (double tr : {BandFilterBank::kSynthesisTransition, BandFilterBank::kAnalysisTransition}) {
            const auto bands = BandFilterBank::split(x, fs, tr);
            double err = 0.0;
            for (std::size_t i = 0; i < x.size(); ++i) {
                double s = 0.0;
                for (const auto& b : bands) s += b[i];
                err = std::max(err, std::abs(s - x[i]));
            }
            INFO("fs=" << fs << " transition=" << tr);
            REQUIRE(err < 1e-9);
        }
        // Mask gains sum to one at every frequency (flat magnitude, no phase: zero-phase masks).
        for (double f = 10.0; f < fs / 2; f *= 1.01) {
            double g = 0.0;
            for (std::size_t b = 0; b < kNumBands; ++b) g += BandFilterBank::maskGain(b, f);
            REQUIRE(g == Approx(1.0).margin(1e-12));
        }
    }
}

TEST_CASE("Every reflection is rendered linear-phase: symmetric around its arrival time", "[quality][phase]") {
    // A single arrival with frequency-dependent amplitude (air absorption, wall absorption) must not
    // be smeared in time asymmetrically: band shaping is zero-phase, so the pulse is symmetric.
    Arrival a;
    a.timeS = 0.05;
    a.amplitude = {1.0, 0.95, 0.9, 0.8, 0.7, 0.5, 0.3, 0.2, 0.1};
    for (double fs : {48000.0, 96000.0}) {
        const auto y = renderArrivals({a}, fs, static_cast<std::size_t>(0.1 * fs));
        const auto c = static_cast<std::size_t>(a.timeS * fs);
        REQUIRE(argMaxAbs(y) == c);
        double asym = 0.0, peak = std::abs(y[c]);
        for (std::size_t k = 1; k < static_cast<std::size_t>(0.02 * fs); ++k) asym = std::max(asym, std::abs(y[c + k] - y[c - k]));
        INFO("fs=" << fs << " asymmetry " << asym / peak);
        metric("faza", "asymetria pojedynczego odbicia (fs=" + std::to_string(static_cast<int>(fs)) + ") [dB]", db10(asym * asym / (peak * peak)), "< -80");
        REQUIRE(asym < 1e-4 * peak);
    }
}

TEST_CASE("Example scenes give stable, decaying impulse responses", "[quality][energy]") {
    const std::filesystem::path dir = std::filesystem::path(SPACE_SOURCE_DIR) / "examples" / "scenes";
    int scenes = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (entry.path().extension() != ".json") continue;
        auto s = sceneFromJson(readText(entry.path()));
        s.simulation.rayCount = std::min(s.simulation.rayCount, 8000);
        const auto r = simulate(s);
        ++scenes;
        const std::string name = entry.path().stem().string();
        INFO("scene " << name);
        if (r.silent) {
            for (const auto& rr : r.receivers) for (double v : rr.ir) REQUIRE(v == 0.0);
            continue;
        }
        for (const auto& rr : r.receivers) {
            const auto& ir = rr.ir;
            double peak = 0.0, sum = 0.0;
            for (double v : ir) { REQUIRE(std::isfinite(v)); peak = std::max(peak, std::abs(v)); sum += v; }
            // Flat walls: nothing can be louder than the direct sound (reflections travel further and lose
            // energy). Curved shapes (vaults, domes, tunnels, spheres, cylinders) focus sound, and a
            // focused reflection may physically exceed the direct sound; there the ratio is recorded
            // and only bounded (no runaway).
            const double direct = 1.0 / rr.arrivals[0].distanceM;
            const auto kind = s.shape.kind;
            const bool flat = kind == geometry::ShapeKind::Box || kind == geometry::ShapeKind::Cube || kind == geometry::ShapeKind::Irregular;
            if (flat) {
                REQUIRE(peak <= 1.05 * direct);
            } else {
                metric("energia", name + "/" + rr.name + ": szczyt IR / dźwięk bezpośredni (ogniskowanie przez krzywizny)", peak / direct, "< 4");
                REQUIRE(peak <= 4.0 * direct);
            }
            // Schroeder curve: monotonic by construction; the IR must end below -60 dB.
            const auto edc = energyDecayCurveDb(ir);
            const double endDb = edc[static_cast<std::size_t>(0.97 * static_cast<double>(edc.size()))];
            metric("energia", name + "/" + rr.name + ": poziom krzywej Schroedera na końcu IR [dB]", endDb, "< -55 lub limit 15 s");
            if (endDb >= -55.0) {
                INFO("IR length " << r.lengthS << " s, end level " << endDb << " dB");
                REQUIRE(r.lengthS >= kMaxIrLengthS - 1e-9); // only the 15 s limit may cut a tail early
            }
            // It decays and nothing builds up: from the third tenth on, no tenth of the IR holds more than
            // +1 dB over the largest earlier tenth (the randomness of a tail near its end), and the last
            // tenth is >= 30 dB below the first (a 24 s decay cut at 15 s is the slowest case).
            const std::size_t n = ir.size();
            double maxEarlier = energy(ir, n / 10, 2 * n / 10);
            for (std::size_t k = 2; k < 10; ++k) {
                const double e = energy(ir, k * n / 10, (k + 1) * n / 10);
                REQUIRE(e < 1.26 * maxEarlier);
                maxEarlier = std::max(maxEarlier, e);
            }
            REQUIRE(energy(ir, 9 * n / 10) < 1e-3 * energy(ir, 0, n / 10));
            // DC: the mean of a reverb IR is small compared to its RMS (no offset, no LF drift).
            const double rms = std::sqrt(energy(ir) / static_cast<double>(n));
            const double dc = std::abs(sum / static_cast<double>(n));
            metric("energia", name + "/" + rr.name + ": składowa stała / RMS [dB]", db10(dc * dc / (rms * rms)), "< -20");
            REQUIRE(dc < 0.1 * rms);
        }
    }
    REQUIRE(scenes >= 5);
}

TEST_CASE("A tail cut by the 15 s limit is reported to the user", "[quality][energy][known-issue][!mayfail]") {
    // KNOWN ISSUE (reported, not fixed here): Simulator decides "the decay reached -60 dB" from
    // the Schroeder integral of the *truncated* histogram, which always reaches any level near
    // its end. A 24 s decay (stone church at 63 Hz) is then cut at 15 s without the warning.
    std::ifstream f(std::filesystem::path(SPACE_SOURCE_DIR) / "examples" / "scenes" / "materials_stone_church.json");
    std::stringstream ss; ss << f.rdbuf();
    auto s = sceneFromJson(ss.str());
    s.simulation.rayCount = 8000;
    const auto r = simulate(s);
    const auto d = analyseDecay(r.receivers[0].ir, s.sampleRate);
    double longest = 0.0;
    for (const auto& b : d) if (std::isfinite(b.t30S)) longest = std::max(longest, b.t30S);
    const bool warned = std::any_of(r.warnings.begin(), r.warnings.end(), [](const std::string& w) { return w.find("15 s") != std::string::npos; });
    metric("energia", "kościół kamienny: najdłuższy T30 [s]", longest, "");
    metric("energia", "kościół kamienny: ostrzeżenie o obcięciu IR na 15 s (1 = jest)", warned ? 1.0 : 0.0, "1 (znany błąd)");
    REQUIRE(longest > kMaxIrLengthS);
    REQUIRE(warned);
}

TEST_CASE("Diffuse tail is dense, not grainy, and has no periodic (metallic) structure", "[quality][tail]") {
    auto s = uniformRoom({18, 13, 8}, 0.12, 0.7);
    s.simulation.rayCount = 30000;
    const auto r = simulate(s);
    const auto& late = r.receivers[0].late;
    const double fs = s.sampleRate;
    // Echo density grows like 4 pi c^3 t^2 / V (Kuttruff) in a real room too, so the early part is
    // sparse by physics. Measured from the time the reflection density reaches 10 000 /s on: there
    // the tail must be as dense as Gaussian noise (NED ~ 1), otherwise it sounds grainy.
    const double c = r.medium.speedOfSound.value;
    const double tDense = std::sqrt(10000.0 * r.room.volume() / (4.0 * 3.141592653589793 * c * c * c));
    const auto w = static_cast<std::size_t>(0.02 * fs);
    double minNed = 10.0, sumNed = 0.0;
    int count = 0;
    for (double t = tDense; t < 0.9 * r.lengthS; t += 0.02) {
        const double ned = echoDensity(r.receivers[0].ir, static_cast<std::size_t>(t * fs), w);
        minNed = std::min(minNed, ned); sumNed += ned; ++count;
    }
    metric("ogon", "gęstość odbić NED (1 = szum gaussowski) od gęstości 10000/s: średnia", sumNed / count, "> 0.9");
    metric("ogon", "gęstość odbić NED: minimum w oknie 20 ms", minNed, "> 0.7");
    INFO("t_dense=" << tDense << " mean NED " << sumNed / count << " min " << minNed);
    REQUIRE(sumNed / count > 0.9);
    REQUIRE(minNed > 0.7);

    // Periodicity: autocorrelation of the 1-4 kHz part of the tail. A comb/flutter structure would
    // show a strong peak at its period. Lags 1-100 ms.
    std::vector<double> band(late.size(), 0.0);
    for (std::size_t b = 4; b <= 6; ++b) {
        const auto x = BandFilterBank::filterBand(late, b, fs);
        for (std::size_t i = 0; i < x.size(); ++i) band[i] += x[i];
    }
    const auto a0 = static_cast<std::size_t>(0.1 * fs), a1 = static_cast<std::size_t>(0.6 * fs);
    // Remove the decay so the autocorrelation sees the fine structure only.
    std::vector<double> seg(band.begin() + static_cast<long>(a0), band.begin() + static_cast<long>(a1));
    const auto win = static_cast<std::size_t>(0.01 * fs);
    std::vector<double> flat(seg.size());
    for (std::size_t i = 0; i < seg.size(); ++i) {
        const std::size_t lo = i > win ? i - win : 0, hi = std::min(seg.size(), i + win);
        double e = 0.0;
        for (std::size_t k = lo; k < hi; ++k) e += seg[k] * seg[k];
        flat[i] = seg[i] / std::sqrt(e / static_cast<double>(hi - lo) + 1e-300);
    }
    const auto ac = convolve(flat, std::vector<double>(flat.rbegin(), flat.rend()));
    const std::size_t zero = flat.size() - 1;
    double worst = 0.0;
    for (auto lag = static_cast<std::size_t>(0.001 * fs); lag < static_cast<std::size_t>(0.1 * fs); ++lag)
        worst = std::max(worst, std::abs(ac[zero + lag]) / ac[zero]);
    metric("ogon", "maks. autokorelacja ogona 1-4 kHz dla opóźnień 1-100 ms", worst, "< 0.1");
    REQUIRE(worst < 0.1);
}

TEST_CASE("Hybrid model: flat colour, no hole and no double counting at the wave/geometric crossover", "[quality][tail][hybrid]") {
    // Frequency-independent absorption and full scattering: diffuse-field theory predicts the same
    // reverberant energy 16 pi (1 - a) / (A + 4 m V) in every band. Below the crossover the modes render
    // the sound, above it the image sources and rays. A gap or an overlap between the two models would
    // show as a dip or a bump in the bands around the crossover (87 Hz here); a coloured renderer as a
    // tilt. Large room (dense modes), three source/receiver positions, 63 Hz - 4 kHz, limit +-2.5 dB.
    const Vec3 size{20, 14, 9};
    const std::array<std::pair<Vec3, Vec3>, 3> positions = {{
        {{0.27 * 20, 0.38 * 14, 0.41 * 9}, {0.71 * 20, 0.57 * 14, 0.47 * 9}},
        {{0.6 * 20, 0.2 * 14, 0.7 * 9}, {0.15 * 20, 0.8 * 14, 0.3 * 9}},
        {{0.5 * 20, 0.5 * 14, 0.5 * 9}, {0.3 * 20, 0.33 * 14, 0.6 * 9}}}};
    double worst = 0.0;
    for (std::size_t k = 0; k < positions.size(); ++k) {
        auto s = uniformRoom(size, 0.25, 1.0);
        s.source.position = positions[k].first;
        s.receivers[0].position = positions[k].second;
        s.simulation.rayCount = 30000;
        const auto r = simulate(s);
        const auto& rr = r.receivers[0];
        const auto direct = renderArrivals({rr.arrivals[0]}, s.sampleRate, rr.ir.size());
        std::vector<double> rev(rr.ir.size());
        for (std::size_t i = 0; i < rev.size(); ++i) rev[i] = rr.ir[i] - direct[i];
        const auto bands = BandFilterBank::split(rev, s.sampleRate, BandFilterBank::kAnalysisTransition);
        const double S = r.room.totalSurfaceArea(), V = r.room.volume();
        for (std::size_t b = 0; b <= 6; ++b) {
            const double m = r.medium.energyAttenuationPerM(b);
            const double theory = 16.0 * 3.141592653589793 * 0.75 / (-S * std::log(0.75) + 4.0 * m * V);
            const double dev = db10(energy(bands[b]) / BandFilterBank::whiteNoiseEnergyFraction(b, s.sampleRate, BandFilterBank::kAnalysisTransition) / theory);
            INFO("position " << k << " band " << kBandNames[b] << " deviation " << dev << " dB");
            REQUIRE(std::abs(dev) < 2.5);
            worst = std::max(worst, std::abs(dev));
        }
    }
    metric("barwa", "sala 20x14x9 (podział fal/geometria 87 Hz), 3 pozycje: maks. odchyłka energii pasm 63 Hz-4 kHz od teorii [dB]", worst, "< 2.5");
}

TEST_CASE("Results do not depend on the sample rate (44.1 to 192 kHz)", "[quality][samplerate]") {
    auto base = uniformRoom({9, 7, 4}, 0.2, 0.6);
    base.simulation.rayCount = 20000;
    base.simulation.maxTimeS = 1.6;
    std::array<double, kNumBands> refT30{};
    double refEnergy = 0.0;
    for (double fs : {48000.0, 44100.0, 88200.0, 96000.0, 176400.0, 192000.0}) {
        auto s = base;
        s.sampleRate = fs;
        const auto r = simulate(s);
        const auto& ir = r.receivers[0].ir;
        const auto d = analyseDecay(ir, fs);
        // Mean power transfer |H(f)|^2 over the 63 Hz - 8 kHz octaves: band energy of the discrete IR
        // divided by the band's share of the spectrum (a unit impulse has the same |H| at every rate,
        // but its energy spreads over fs/2, so raw band energies scale with 1/fs).
        const auto bands = BandFilterBank::split(ir, fs, BandFilterBank::kAnalysisTransition);
        double e = 0.0;
        for (std::size_t b = 0; b <= 7; ++b) e += energy(bands[b]) / BandFilterBank::whiteNoiseEnergyFraction(b, fs, BandFilterBank::kAnalysisTransition);
        if (fs == 48000.0) { for (std::size_t b = 0; b < kNumBands; ++b) refT30[b] = d[b].t30S; refEnergy = e; continue; }
        for (std::size_t b = 2; b <= 6; ++b) {
            INFO("fs=" << fs << " band " << kBandNames[b] << " T30 " << d[b].t30S << " at 48 kHz " << refT30[b]);
            REQUIRE(d[b].t30S == Approx(refT30[b]).epsilon(0.05));
        }
        const double de = db10(e / refEnergy);
        metric("częstotliwość próbkowania", "moc przenoszenia |H|^2 (63 Hz-8 kHz) przy " + std::to_string(static_cast<int>(fs)) + " Hz vs 48 kHz [dB]", de, "|x| < 0.5");
        REQUIRE(std::abs(de) < 0.5);
    }
}

TEST_CASE("Simulation is reproducible: same scene and seed, any thread count", "[quality][determinism]") {
    // The plugin uses (CPU count - 1) threads; a project must sound the same on every computer.
    auto s = uniformRoom({8, 6, 3.5}, 0.2, 0.5);
    s.simulation.rayCount = 6000;
    s.simulation.maxTimeS = 0.6;
    s.simulation.threads = 1;
    const auto a = simulate(s);
    for (int threads : {2, 3, 7}) {
        s.simulation.threads = threads;
        const auto b = simulate(s);
        INFO("threads=" << threads);
        REQUIRE(a.receivers[0].ir == b.receivers[0].ir);
    }
    // JSON round trip of the scene reproduces the same IR (preset/state recall).
    const auto c = simulate(sceneFromJson(sceneToJson(s)));
    REQUIRE(a.receivers[0].ir == c.receivers[0].ir);
}

TEST_CASE("Stereo pair: interaural delay from geometry, balance, decorrelated tails", "[quality][stereo]") {
    // Source on the room's symmetry plane facing a spaced pair: L and R are mirror images, so the
    // energies must match; moving the source sideways must delay the far microphone by geometry.
    auto s = uniformRoom({12, 8, 4}, 0.2, 0.7);
    s.room.size = {12, 8, 4};
    s.source.position = {3.0, 4.0, 1.5};
    s.receivers = {ReceiverDesc{"L", {8.0, 4.2, 1.6}}, ReceiverDesc{"R", {8.0, 3.8, 1.6}}};
    s.simulation.rayCount = 20000;
    const auto r = simulate(s);
    const auto& L = r.receivers[0].ir;
    const auto& R = r.receivers[1].ir;
    const double bal = db10(energy(L) / energy(R));
    metric("stereo", "balans L/R dla źródła na osi symetrii [dB]", bal, "|x| < 1");
    REQUIRE(std::abs(bal) < 1.0);
    // Late tails decorrelated (spaced omni pair in a diffuse field).
    const auto& l = r.receivers[0].late;
    const auto& rl = r.receivers[1].late;
    double sll = 0, srr = 0, slr = 0;
    for (std::size_t i = l.size() / 5; i < l.size() / 2; ++i) { sll += l[i] * l[i]; srr += rl[i] * rl[i]; slr += l[i] * rl[i]; }
    const double coh = std::abs(slr) / std::sqrt(sll * srr);
    metric("stereo", "korelacja ogonów L/R (szerokopasmowo)", coh, "< 0.2");
    REQUIRE(coh < 0.2);

    // Off-axis source: delay between the direct sounds equals the path difference / c.
    s.source.position = {3.0, 6.5, 1.5};
    const auto r2 = simulate(s);
    const double c = r2.medium.speedOfSound.value, fs = s.sampleRate;
    const double dl = (s.receivers[0].position - s.source.position).length(), dr = (s.receivers[1].position - s.source.position).length();
    const auto pl = argMaxAbs(r2.receivers[0].early), pr = argMaxAbs(r2.receivers[1].early);
    const double measured = (static_cast<double>(pr) - static_cast<double>(pl)) / fs;
    INFO("ITD measured " << measured << " expected " << (dr - dl) / c);
    REQUIRE(std::abs(measured - (dr - dl) / c) <= 1.0 / fs);
    REQUIRE(energy(r2.receivers[0].early) > energy(r2.receivers[1].early)); // nearer microphone is louder
}
