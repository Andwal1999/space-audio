#include "space/acoustics/Analysis.h"
#include "space/acoustics/Simulator.h"
#include "catch_amalgamated.hpp"
#include <cmath>

using namespace space;
using Catch::Approx;

namespace {
SceneDesc diffuseRoom(double alpha) {
    SceneDesc s;
    s.room.size = {10.0, 8.0, 5.0};
    for (auto& w : s.room.surfaces) { w.absorption = filledBands(alpha); w.scattering = filledBands(0.8); }
    s.source.position = {2.5, 3.0, 1.6};
    s.receivers = {ReceiverDesc{"L", {7.0, 4.8, 1.7}}, ReceiverDesc{"R", {7.0, 5.3, 1.7}}};
    s.simulation.rayCount = 20000;
    return s;
}
} // namespace

TEST_CASE("Simulated T30 lies in the diffuse-field range between Eyring and Sabine") {
    // Ray tracing in a room with high scattering is expected between the Eyring estimate
    // (perfectly diffuse) and Sabine (low-absorption limit). 5 % tolerance on both ends
    // covers the stochastic error of the simulation.
    for (double alpha : {0.1, 0.3}) {
        const auto s = diffuseRoom(alpha);
        const auto r = simulate(s);
        const auto d = analyseDecay(r.receivers[0].ir, s.sampleRate);
        for (std::size_t b = 2; b <= 6; ++b) {
            const double ey = eyringT60(s.room, r.medium, b), sa = sabineT60(s.room, r.medium, b);
            INFO("alpha=" << alpha << " band=" << kBandNames[b] << " T30=" << d[b].t30S << " Eyring=" << ey << " Sabine=" << sa);
            REQUIRE(d[b].t30S > 0.95 * ey);
            REQUIRE(d[b].t30S < 1.05 * sa);
        }
    }
}

TEST_CASE("Rendered IR decay follows the ray-traced energy decay") {
    const auto s = diffuseRoom(0.3);
    const auto r = simulate(s);
    const auto& rr = r.receivers[0];
    const auto d = analyseDecay(rr.ir, s.sampleRate);
    for (std::size_t b = 2; b <= 7; ++b) {
        // T30 of the histogram itself (Schroeder integration over bins).
        std::vector<double> e(rr.histogram.bins.size());
        double acc = 0;
        for (std::size_t i = e.size(); i-- > 0;) { acc += rr.histogram.bins[i][b]; e[i] = acc; }
        std::size_t i5 = 0, i35 = 0;
        for (std::size_t i = 0; i < e.size(); ++i) {
            const double db = 10.0 * std::log10(e[i] / e[0]);
            if (!i5 && db <= -5.0) i5 = i;
            if (db <= -35.0) { i35 = i; break; }
        }
        const double histT30 = 2.0 * static_cast<double>(i35 - i5) * rr.histogram.binWidthS;
        INFO("band=" << kBandNames[b] << " IR T30=" << d[b].t30S << " histogram T30=" << histT30);
        REQUIRE(d[b].t30S == Approx(histT30).epsilon(0.08));
    }
}

TEST_CASE("Vacuum produces exact silence") {
    auto s = diffuseRoom(0.2);
    s.medium.type = MediumType::Vacuum;
    const auto r = simulate(s);
    REQUIRE(r.silent);
    for (const auto& rr : r.receivers) for (double v : rr.ir) REQUIRE(v == 0.0);
}

TEST_CASE("Same scene and seed give a bit-identical IR") {
    auto s = diffuseRoom(0.3);
    s.simulation.rayCount = 4000;
    s.simulation.maxTimeS = 0.5;
    const auto a = simulate(s), b = simulate(s);
    REQUIRE(a.receivers[0].ir == b.receivers[0].ir);
}

TEST_CASE("Spaced receivers get decorrelated late tails") {
    auto s = diffuseRoom(0.2);
    s.simulation.rayCount = 8000;
    const auto r = simulate(s);
    const auto& l = r.receivers[0].late;
    const auto& rr = r.receivers[1].late;
    double sll = 0, srr = 0, slr = 0;
    for (std::size_t i = l.size() / 4; i < l.size() / 2; ++i) { sll += l[i] * l[i]; srr += rr[i] * rr[i]; slr += l[i] * rr[i]; }
    REQUIRE(std::abs(slr / std::sqrt(sll * srr)) < 0.2);
}

TEST_CASE("Scene JSON round trip") {
    const auto s = diffuseRoom(0.25);
    const auto t = sceneFromJson(sceneToJson(s));
    REQUIRE(t.room.size.x == s.room.size.x);
    REQUIRE(t.receivers.size() == 2);
    REQUIRE(t.room.surfaces[3].absorption[5] == Approx(0.25));
}

TEST_CASE("Invalid scenes are rejected with a message") {
    REQUIRE_THROWS(sceneFromJson(R"({"room":{"dimensions":[5,4]}})"));
    REQUIRE_THROWS(sceneFromJson(R"({"room":{"dimensions":[5,4,3]},"surfaces":{"all":{"absorption":1.5}}})"));
}
