#include "space/acoustics/ImageSource.h"
#include "space/acoustics/Modes.h"
#include "catch_amalgamated.hpp"
#include <algorithm>
#include <cmath>

using namespace space;
using Catch::Approx;

namespace {
ShoeboxRoom rigidRoom() {
    ShoeboxRoom r;
    r.size = {7.0, 5.0, 3.0};
    for (auto& s : r.surfaces) { s.absorption = filledBands(0.0); s.scattering = filledBands(0.0); }
    return r;
}
MediumProperties lossless(double c = 343.0) {
    MediumProperties m;
    m.speedOfSound = {c, Confidence::Analytic};
    m.attenuationDbPerM.fill(0.0);
    return m;
}
} // namespace

TEST_CASE("Direct sound and first-order reflections have exact geometric delays") {
    const auto room = rigidRoom();
    const auto m = lossless();
    const Vec3 src{2.0, 1.5, 1.2}, rcv{5.0, 3.0, 1.6};
    const auto arr = computeImageSources(room, m, src, rcv, 1);
    REQUIRE(arr.size() == 7); // direct + 6 walls
    REQUIRE(arr[0].order == 0);
    REQUIRE(arr[0].timeS == Approx((rcv - src).length() / 343.0).epsilon(1e-12));
    // Floor reflection: mirror the source in z = 0.
    const Vec3 floorImg{src.x, src.y, -src.z};
    const double dFloor = (floorImg - rcv).length();
    const bool found = std::any_of(arr.begin(), arr.end(), [&](const Arrival& a) {
        return a.order == 1 && std::abs(a.distanceM - dFloor) < 1e-12; });
    REQUIRE(found);
    // Rigid walls, no air loss: amplitude is pure spherical spreading 1/d.
    for (const auto& a : arr) REQUIRE(a.amplitude[4] == Approx(1.0 / a.distanceM).epsilon(1e-12));
}

TEST_CASE("Number of image sources per order matches the shoebox formula") {
    const auto arr = computeImageSources(rigidRoom(), lossless(), {2, 2, 1}, {4, 3, 2}, 4);
    std::array<int, 5> count{};
    for (const auto& a : arr) ++count[a.order];
    // Images of order n in a shoebox: 4n^2 + 2 for n >= 1.
    REQUIRE(count[0] == 1);
    for (int n = 1; n <= 4; ++n) REQUIRE(count[n] == 4 * n * n + 2);
}

TEST_CASE("Reciprocity: swapping source and receiver gives the same arrivals") {
    const auto room = rigidRoom();
    const auto m = lossless();
    const Vec3 a{1.3, 2.2, 0.9}, b{5.5, 3.1, 2.1};
    const auto ab = computeImageSources(room, m, a, b, 3);
    const auto ba = computeImageSources(room, m, b, a, 3);
    REQUIRE(ab.size() == ba.size());
    for (std::size_t i = 0; i < ab.size(); ++i) REQUIRE(ab[i].timeS == Approx(ba[i].timeS).epsilon(1e-12));
}

TEST_CASE("Rendered direct sound peaks at the exact sample") {
    const auto room = rigidRoom();
    const auto m = lossless();
    const Vec3 src{2.0, 2.5, 1.5}, rcv{5.0, 2.5, 1.5}; // 3 m apart
    auto arr = computeImageSources(room, m, src, rcv, 0);
    const double fs = 48000.0;
    const auto ir = renderArrivals(arr, fs, 2048);
    const auto peak = std::distance(ir.begin(), std::max_element(ir.begin(), ir.end()));
    REQUIRE(peak == static_cast<long>(std::lround(3.0 / 343.0 * fs)));
    // Band-limited kernel (cutoff 0.95 Nyquist) at a fractional position: the sampled peak is lower
    // than 1/d, but the energy equals (1/d)^2 * cutoff.
    double energy = 0;
    for (double v : ir) energy += v * v;
    REQUIRE(energy == Approx(0.95 / 9.0).epsilon(0.02));
}

TEST_CASE("Analytic shoebox modes") {
    ShoeboxRoom r;
    r.size = {5.0, 4.0, 3.0};
    const auto modes = shoeboxModes(r, 343.0, 100.0);
    REQUIRE_FALSE(modes.empty());
    REQUIRE(modes[0].frequencyHz == Approx(343.0 / 10.0));
    REQUIRE(modes[0].nx == 1);
    REQUIRE(modes[0].kind == ModeKind::Axial);
    REQUIRE(schroederFrequency(2.0, 2000.0) == Approx(63.2456).epsilon(1e-4));
}
