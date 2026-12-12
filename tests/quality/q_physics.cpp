// Quality suite, part 1: physics against analytic solutions.
//  - speed of sound and arrival times (direct sound, image sources) for several media and temperatures
//  - spherical spreading and air absorption of the direct sound
//  - room modes of a shoebox against the exact formula and Weyl's asymptotic mode count
//  - reverberation time against Sabine/Eyring in diffuse rooms
//  - reverberant energy against the diffuse-field (statistical) theory
#include "QualityUtil.h"
#include "space/acoustics/Analysis.h"
#include "space/acoustics/ImageSource.h"
#include "space/acoustics/ModalModel.h"
#include "space/acoustics/Modes.h"
#include "space/core/FFT.h"
#include "space/acoustics/Simulator.h"
#include "space/core/Constants.h"
#include "catch_amalgamated.hpp"
#include <algorithm>
#include <cmath>
#include <sstream>

using namespace space;
using namespace space::quality;
using Catch::Approx;

TEST_CASE("Speed of sound of dry air follows the ideal-gas law over temperature", "[quality][physics]") {
    // Dry air (no water vapour), 1 atm: c = sqrt(gamma R T / M) with gamma = 1.4, M = 28.9647 g/mol.
    // Real-gas corrections at 1 atm are < 0.05 %, so 0.2 % is a strict limit.
    for (double tC : {-40.0, -20.0, 0.0, 20.0, 40.0, 60.0, 100.0}) {
        MediumState st;
        st.temperatureC = tC;
        st.relativeHumidityPercent = 0.0;
        const auto m = computeMedium(st);
        const double ref = std::sqrt(1.4 * constants::R * (tC + constants::kelvinOffset) / 0.0289647);
        const double rel = m.speedOfSound.value / ref - 1.0;
        INFO("T=" << tC << " C: c=" << m.speedOfSound.value << " reference " << ref);
        std::ostringstream n; n << "c powietrza suchego " << tC << " C, odchylenie [%]";
        metric("fizyka", n.str(), 100.0 * rel, "|x| < 0.2");
        REQUIRE(std::abs(rel) < 0.002);
    }
}

TEST_CASE("Direct sound arrives at d / c in the rendered impulse response", "[quality][physics]") {
    // The direct sound is rendered as a zero-phase band-limited impulse: its peak must sit on the
    // sample nearest to d / c * fs, for every medium (the medium sets c).
    struct Case { const char* name; MediumState st; };
    std::vector<Case> cases;
    cases.push_back({"powietrze 20 C", MediumState{}});
    { MediumState s; s.temperatureC = -30.0; cases.push_back({"powietrze -30 C", s}); }
    { MediumState s; s.temperatureC = 80.0; cases.push_back({"powietrze 80 C", s}); }
    cases.push_back({"hel", MediumState::pure(Gas::Helium)});
    cases.push_back({"CO2", MediumState::pure(Gas::CarbonDioxide)});
    cases.push_back({"ksenon", MediumState::pure(Gas::Xenon)});
    for (double fs : {44100.0, 48000.0, 96000.0, 192000.0}) {
        for (const auto& c : cases) {
            auto s = uniformRoom({12.0, 9.0, 5.0}, 0.9, 0.0); // absorbent walls: the direct sound dominates
            s.medium = c.st;
            s.sampleRate = fs;
            s.simulation.rayCount = 500;
            s.simulation.maxTimeS = 0.3;
            const auto r = simulate(s);
            const double d = (s.receivers[0].position - s.source.position).length();
            const double expected = d / r.medium.speedOfSound.value * fs;
            const auto& early = r.receivers[0].early;
            const auto peak = argMaxAbs(early);
            INFO(c.name << " fs=" << fs << " c=" << r.medium.speedOfSound.value << " expected sample " << expected << " peak " << peak);
            REQUIRE(std::abs(static_cast<double>(peak) - expected) <= 0.5 + 1e-9);
            // Arrival list carries the exact time.
            REQUIRE(r.receivers[0].arrivals[0].timeS == Approx(d / r.medium.speedOfSound.value).epsilon(1e-12));
        }
    }
}

TEST_CASE("Every image-source arrival time equals the mirrored-geometry distance over c", "[quality][physics]") {
    // Independent re-derivation: enumerate the lattice of mirrored sources (2 n L +- s) and compare
    // the sorted set of distances with what the engine returns, up to order 3.
    ShoeboxRoom room;
    room.size = {7.3, 5.1, 3.2};
    for (auto& w : room.surfaces) { w.absorption = filledBands(0.2); w.scattering = filledBands(0.0); }
    MediumProperties m;
    m.speedOfSound = {343.2, Confidence::Analytic};
    m.attenuationDbPerM.fill(0.0);
    const Vec3 src{1.9, 1.3, 1.1}, rcv{5.6, 3.7, 1.7};
    const int maxOrder = 3;
    const auto arr = computeImageSources(room, m, src, rcv, maxOrder);
    std::vector<double> ref;
    for (int nx = -3; nx <= 3; ++nx)
        for (int ny = -3; ny <= 3; ++ny)
            for (int nz = -3; nz <= 3; ++nz)
                for (int px = 0; px < 2; ++px)
                    for (int py = 0; py < 2; ++py)
                        for (int pz = 0; pz < 2; ++pz) {
                            auto coord = [&](int n, int p, double s, double L) { return 2.0 * n * L + (p ? -s : s); };
                            auto order = [](int n, int p) { return p ? std::abs(2 * n - 1) : std::abs(2 * n); };
                            const int o = order(nx, px) + order(ny, py) + order(nz, pz);
                            if (o > maxOrder) continue;
                            const Vec3 img{coord(nx, px, src.x, room.size.x), coord(ny, py, src.y, room.size.y), coord(nz, pz, src.z, room.size.z)};
                            ref.push_back((img - rcv).length() / 343.2);
                        }
    std::sort(ref.begin(), ref.end());
    REQUIRE(ref.size() == arr.size());
    double worst = 0.0;
    for (std::size_t i = 0; i < ref.size(); ++i) worst = std::max(worst, std::abs(ref[i] - arr[i].timeS));
    metric("fizyka", "źródła pozorne rzędu <= 3: max błąd czasu [ns]", worst * 1e9, "< 1");
    REQUIRE(worst < 1e-9);
}

TEST_CASE("Direct sound follows 1/r spreading and the medium's absorption", "[quality][physics]") {
    // Pressure amplitude at distance d: (1/d) * 10^(-alpha_dB * d / 20) per band. Checked on the
    // arrival amplitudes for air and helium at short and long distance.
    for (const auto& st : {MediumState{}, MediumState::pure(Gas::Helium)}) {
        auto s = uniformRoom({60.0, 10.0, 6.0}, 0.5, 0.0);
        s.medium = st;
        const auto med = computeMedium(st);
        for (double d : {1.0, 5.0, 40.0}) {
            const Vec3 src{5.0, 5.0, 3.0}, rcv{5.0 + d, 5.0, 3.0};
            const auto arr = computeImageSources(s.room, med, src, rcv, 0);
            REQUIRE(arr.size() == 1);
            for (std::size_t b = 0; b < kNumBands; ++b) {
                const double expected = (1.0 / d) * std::pow(10.0, -med.attenuationDbPerM[b] * d / 20.0);
                INFO("d=" << d << " band " << kBandNames[b]);
                REQUIRE(arr[0].amplitude[b] == Approx(expected).epsilon(1e-9));
            }
        }
    }
}

TEST_CASE("Shoebox mode frequencies match the analytic formula and Weyl's mode count", "[quality][physics]") {
    ShoeboxRoom room;
    room.size = {7.0, 5.0, 3.0};
    const double c = 343.0;
    const auto modes = shoeboxModes(room, c, 300.0);
    // Exact formula f = c/2 sqrt((nx/Lx)^2 + (ny/Ly)^2 + (nz/Lz)^2).
    for (const auto& md : modes) {
        const double f = 0.5 * c * std::sqrt(std::pow(md.nx / 7.0, 2) + std::pow(md.ny / 5.0, 2) + std::pow(md.nz / 3.0, 2));
        REQUIRE(md.frequencyHz == Approx(f).epsilon(1e-12));
    }
    REQUIRE(modes.front().frequencyHz == Approx(c / 14.0).epsilon(1e-12)); // (1,0,0)
    // Weyl / Bolt: N(f) = 4 pi V f^3 / 3c^3 + pi S f^2 / 4c^2 + L f / 8c, L = 4 (Lx+Ly+Lz).
    const double V = room.volume(), S = room.totalSurfaceArea(), L = 4.0 * (7.0 + 5.0 + 3.0);
    for (double f : {150.0, 200.0, 300.0}) {
        const double weyl = 4.0 * constants::pi * V * f * f * f / (3.0 * c * c * c) + constants::pi * S * f * f / (4.0 * c * c) + L * f / (8.0 * c);
        const auto n = std::count_if(modes.begin(), modes.end(), [&](const RoomMode& m) { return m.frequencyHz <= f; });
        const double rel = static_cast<double>(n) / weyl - 1.0;
        INFO("f=" << f << " modes " << n << " Weyl " << weyl);
        std::ostringstream name; name << "liczba modów do " << f << " Hz vs wzór Weyla [%]";
        metric("fizyka", name.str(), 100.0 * rel, "|x| < 10");
        REQUIRE(std::abs(rel) < 0.10);
    }
    // Modes scale with the speed of sound (helium vs air): f ~ c.
    const auto he = shoeboxModes(room, 1007.0, 300.0 * 1007.0 / 343.0);
    REQUIRE(he.size() == modes.size());
    for (std::size_t i = 0; i < modes.size(); ++i) REQUIRE(he[i].frequencyHz == Approx(modes[i].frequencyHz * 1007.0 / 343.0).epsilon(1e-9));
}

TEST_CASE("Reverberation time of diffuse rooms agrees with Eyring", "[quality][physics]") {
    // With fully diffuse reflections (scattering 1) and uniform absorption, the statistical theory
    // is valid and Eyring's formula (with air absorption) is the reference. Rooms of different
    // shape and size; tolerance 10 % (stochastic error of the ray tracer and finite room shape).
    struct Room { const char* name; Vec3 size; double alpha; };
    const Room rooms[] = {{"sześcian 5 m", {5, 5, 5}, 0.15},
                          {"pokój 6x4x3", {6, 4, 3}, 0.3},
                          {"sala 20x14x9", {20, 14, 9}, 0.1},
                          {"płaski 16x12x3.5", {16, 12, 3.5}, 0.2}};
    for (const auto& rm : rooms) {
        auto s = uniformRoom(rm.size, rm.alpha, 1.0);
        s.simulation.rayCount = 30000;
        const auto r = simulate(s);
        const auto d = analyseDecay(r.receivers[0].ir, s.sampleRate);
        for (std::size_t b = 2; b <= 6; ++b) {
            const double ey = eyringT60(r.room, r.medium, b);
            const double rel = d[b].t30S / ey - 1.0;
            INFO(rm.name << " band " << kBandNames[b] << " T30=" << d[b].t30S << " Eyring=" << ey);
            std::ostringstream n; n << rm.name << ", a=" << rm.alpha << ", " << kBandNames[b] << " Hz: T30 vs Eyring [%]";
            metric("pogłos", n.str(), 100.0 * rel, "|x| < 10");
            REQUIRE(std::abs(rel) < 0.10);
        }
    }
}

TEST_CASE("Specular rooms decay slower than Eyring, as real smooth rooms do", "[quality][physics]") {
    // Documented behaviour, not an error: with no scattering the field is not diffuse and the
    // decay is longer than the diffuse-field estimate. Recorded for the report.
    auto s = uniformRoom({16, 12, 3.5}, 0.2, 0.0);
    s.simulation.rayCount = 30000;
    const auto r = simulate(s);
    const auto d = analyseDecay(r.receivers[0].ir, s.sampleRate);
    const double ratio = d[4].t30S / eyringT60(r.room, r.medium, 4);
    metric("pogłos", "sala płaska bez rozpraszania, 1k: T30 / Eyring", ratio, "> 1 (fizyczne)");
    REQUIRE(ratio > 1.0);
}

TEST_CASE("Reverberant energy agrees with diffuse-field theory", "[quality][physics]") {
    // Statistical room acoustics: with the direct sound normalised to 1/r^2, the energy of the
    // reverberant part of the impulse response (all reflections) is
    //     E_rev = 16 pi (1 - a) / (A_Eyring + 4 m V),   A_Eyring = -S ln(1 - a).
    // Checked per octave band (filter bank) on rooms with fully diffuse reflections.
    // Limit +-1.5 dB: the theory itself assumes a perfectly diffuse field.
    struct Room { const char* name; Vec3 size; double alpha; };
    const Room rooms[] = {{"pokój 6x4x3", {6, 4, 3}, 0.25}, {"sala 20x14x9", {20, 14, 9}, 0.12}};
    for (const auto& rm : rooms) {
        auto s = uniformRoom(rm.size, rm.alpha, 1.0);
        s.simulation.rayCount = 40000;
        const auto r = simulate(s);
        const auto& rr = r.receivers[0];
        // Reverberant part = full IR minus the direct sound (rendered alone from arrival 0).
        auto direct = renderArrivals({rr.arrivals[0]}, s.sampleRate, rr.ir.size());
        std::vector<double> rev(rr.ir.size());
        for (std::size_t i = 0; i < rev.size(); ++i) rev[i] = rr.ir[i] - direct[i];
        const auto bandsRev = BandFilterBank::split(rev, s.sampleRate, BandFilterBank::kAnalysisTransition);
        const double dist = rr.arrivals[0].distanceM;
        const double S = r.room.totalSurfaceArea(), V = r.room.volume();
        for (std::size_t b = 3; b <= 6; ++b) {
            const double share = BandFilterBank::whiteNoiseEnergyFraction(b, s.sampleRate, BandFilterBank::kAnalysisTransition);
            const double m = r.medium.energyAttenuationPerM(b);
            const double expected = 16.0 * constants::pi * (1.0 - rm.alpha) / (-S * std::log(1.0 - rm.alpha) + 4.0 * m * V);
            // The IR is normalised to the direct sound at 1 m; energy in the band, scaled back to full band.
            const double measured = energy(bandsRev[b]) / share;
            const double errDb = db10(measured / expected);
            INFO(rm.name << " band " << kBandNames[b] << " measured " << measured << " expected " << expected << " (d=" << dist << ")");
            std::ostringstream n; n << rm.name << ", " << kBandNames[b] << " Hz: energia pogłosu vs teoria [dB]";
            metric("energia", n.str(), errDb, "|x| < 1.5");
            REQUIRE(std::abs(errDb) < 1.5);
        }
    }
}

TEST_CASE("Hybrid model: the low-frequency response rings at the room's eigenfrequencies with their damping", "[quality][physics][hybrid]") {
    // A hard 7 x 5 x 3 m room, source and receiver near opposite corners (every mode excited). The
    // spectrum of the rendered IR must have its resonance peaks at the analytic mode frequencies, and
    // the decay of the lowest mode (isolated, 24.5 Hz) must follow the modal damping of ModalModel.
    auto s = uniformRoom({7, 5, 3}, 0.06, 0.1);
    s.source.position = {0.3, 0.3, 0.3};
    s.receivers[0].position = {6.7, 4.7, 2.7};
    s.simulation.rayCount = 4000;
    s.simulation.maxTimeS = 8.0; // longer than any mode's T60 here, so the decay fit sees no truncation
    const auto r = simulate(s);
    const auto& ir = r.receivers[0].ir;
    const double fs = s.sampleRate;
    std::vector<std::complex<double>> spec(nextPowerOfTwo(std::max<std::size_t>(ir.size(), static_cast<std::size_t>(8 * fs))));
    for (std::size_t i = 0; i < ir.size(); ++i) spec[i] = ir[i];
    fft(spec, false);
    const double df = fs / static_cast<double>(spec.size());
    auto mag = [&](double f) { return std::abs(spec[static_cast<std::size_t>(std::lround(f / df))]); };
    const auto modes = dampedShoeboxModes(r.room, r.medium, 60.0);
    int checked = 0;
    double worstHz = 0.0;
    for (std::size_t k = 0; k < modes.size(); ++k) {
        const double f0 = modes[k].mode.frequencyHz;
        // Only modes separated from their neighbours by > 3 Hz have a peak of their own.
        const double prev = k > 0 ? modes[k - 1].mode.frequencyHz : 0.0, next = k + 1 < modes.size() ? modes[k + 1].mode.frequencyHz : 1e9;
        if (f0 - prev < 3.0 || next - f0 < 3.0) continue;
        double bestF = f0, best = 0.0;
        for (double f = f0 - 1.5; f <= f0 + 1.5; f += df) if (mag(f) > best) { best = mag(f); bestF = f; }
        INFO("mode (" << modes[k].mode.nx << "," << modes[k].mode.ny << "," << modes[k].mode.nz << ") " << f0 << " Hz, peak at " << bestF);
        // A peak: clearly above the response half-way to the neighbouring modes.
        REQUIRE(best > 2.0 * mag(0.5 * (f0 + prev)));
        REQUIRE(std::abs(bestF - f0) < 0.5);
        worstHz = std::max(worstHz, std::abs(bestF - f0));
        ++checked;
    }
    metric("fizyka", "pokój 7x5x3: rezonanse w odpowiedzi vs mody analityczne do 60 Hz, maks. odchyłka [Hz]", worstHz, "< 0.5");
    metric("fizyka", "pokój 7x5x3: liczba sprawdzonych modów", checked, ">= 4");
    REQUIRE(checked >= 4);

    // Decay of the (1,0,0) mode: Gaussian band-pass around it (sigma 1 Hz: short time kernel, no long
    // filter tails) and a straight-line fit of the envelope in dB over 30 dB, starting after the onset.
    const auto& m1 = modes.front();
    REQUIRE(m1.mode.nx == 1);
    std::vector<std::complex<double>> narrow(spec.size());
    for (std::size_t i = 0; i <= spec.size() / 2; ++i) {
        const double f = static_cast<double>(i) * df;
        const double g = std::exp(-0.5 * std::pow((f - m1.mode.frequencyHz) / 1.0, 2.0));
        narrow[i] = spec[i] * g;
        if (i > 0 && i < spec.size() / 2) narrow[spec.size() - i] = spec[spec.size() - i] * g;
    }
    fft(narrow, true);
    const auto win = static_cast<std::size_t>(0.05 * fs);
    std::vector<double> tdb, ldb;
    double startDb = 0.0;
    for (std::size_t w0 = static_cast<std::size_t>(0.4 * fs); w0 + win < ir.size(); w0 += win) {
        double e = 0.0;
        for (std::size_t i = w0; i < w0 + win; ++i) e += narrow[i].real() * narrow[i].real();
        const double l = db10(e);
        if (tdb.empty()) startDb = l;
        if (l < startDb - 30.0) break;
        tdb.push_back(static_cast<double>(w0) / fs); ldb.push_back(l);
    }
    REQUIRE(tdb.size() > 10);
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (std::size_t i = 0; i < tdb.size(); ++i) { sx += tdb[i]; sy += ldb[i]; sxx += tdb[i] * tdb[i]; sxy += tdb[i] * ldb[i]; }
    const double nPts = static_cast<double>(tdb.size());
    const double slope = (nPts * sxy - sx * sy) / (nPts * sxx - sx * sx); // dB/s
    const double t60 = -60.0 / slope;
    const double rel = t60 / m1.t60S() - 1.0;
    metric("fizyka", "mod (1,0,0) 24.5 Hz: T60 z odpowiedzi vs tłumienie modelu modalnego [%]", 100.0 * rel, "|x| < 15");
    INFO("T60 measured " << t60 << " model " << m1.t60S());
    REQUIRE(std::abs(rel) < 0.15);
}
