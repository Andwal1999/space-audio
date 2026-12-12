#include "space/geometry/RoomShape.h"
#include <catch_amalgamated.hpp>
#include <algorithm>
#include <cmath>
#include <tuple>

using namespace space;
using namespace space::geometry;
using Catch::Approx;

namespace {
constexpr double kPi = 3.14159265358979323846;

void checkClosedAndInward(const RoomMesh& m) {
    for (const auto& t : m.triangles) {
        const Vec3 c = (m.vertices[t.v[0]] + m.vertices[t.v[1]] + m.vertices[t.v[2]]) * (1.0 / 3.0);
        REQUIRE(m.contains(c + t.normal * 1e-3));
        REQUIRE_FALSE(m.contains(c - t.normal * 1e-3));
    }
}
} // namespace

TEST_CASE("Box mesh matches the shoebox exactly", "[geometry]") {
    RoomShape s;
    s.kind = ShapeKind::Irregular;
    s.splayDeg = 0;
    s.ceilingTiltDeg = 0;
    auto m = buildRoomMesh(s, {7, 5, 3});
    CHECK(m->volume() == Approx(105.0).epsilon(1e-9));
    CHECK(m->totalArea() == Approx(2 * (35 + 21 + 15)).epsilon(1e-9));
    CHECK(m->slotAreas()[SlotFloor] == Approx(35.0));
    CHECK(m->slotAreas()[SlotX0] == Approx(15.0));
    CHECK(m->slotAreas()[SlotY1] == Approx(21.0));
    CHECK(m->faces.size() == 6);
    checkClosedAndInward(*m);
    CHECK(m->contains({1, 1, 1}));
    CHECK_FALSE(m->contains({-0.1, 1, 1}));
    CHECK(m->distanceToSurface({1, 2, 1.5}) == Approx(1.0));
    RayHit h;
    REQUIRE(m->intersect({1, 1, 1}, {1, 0, 0}, 0, 1e9, h));
    CHECK(h.t == Approx(6.0));
}

TEST_CASE("Shape volumes agree with the analytic formulas", "[geometry]") {
    const Vec3 L{20, 12, 10};
    RoomShape s;
    auto vol = [&](ShapeKind k) { s.kind = k; return buildRoomMesh(s, L)->volume(); };

    s.cornerRadiusM = 2.0;
    CHECK(vol(ShapeKind::RoundedBox) == Approx((20.0 * 12 - (4 - kPi) * 4.0) * 10).epsilon(2e-3));
    CHECK(vol(ShapeKind::Cylinder) == Approx(kPi * 10 * 6 * 10).epsilon(4e-3));
    CHECK(vol(ShapeKind::Ellipsoid) == Approx(4.0 / 3.0 * kPi * 10 * 6 * 5).epsilon(1.2e-2));
    CHECK(vol(ShapeKind::Sphere) == Approx(4.0 / 3.0 * kPi * 1000).epsilon(1.2e-2));
    s.vaultFraction = 0.4; s.curvature = 1.0;
    CHECK(vol(ShapeKind::VaultedHall) == Approx((12.0 * 6 + kPi / 4 * 12 * 4) * 20).epsilon(3e-3));
    s.curvature = 0.0; // gable
    CHECK(vol(ShapeKind::VaultedHall) == Approx((12.0 * 6 + 0.5 * 12 * 4) * 20).epsilon(1e-9));
    s.curvature = 1.0; s.vaultFraction = 0.5;
    CHECK(vol(ShapeKind::Dome) == Approx(kPi * 10 * 6 * 5 + 2.0 / 3.0 * kPi * 10 * 6 * 5).epsilon(1.2e-2));
    CHECK(vol(ShapeKind::Tunnel) == Approx((12.0 * 4 + kPi / 4 * 12 * 6) * 20).epsilon(3e-3));
    s.vaultFraction = 0.3;
    CHECK(vol(ShapeKind::IndustrialHall) == Approx(20.0 * 12 * 7 + 0.5 * 20 * 12 * 3).epsilon(1e-9));
}

TEST_CASE("Every shape is closed with inward normals and keeps its interior point inside", "[geometry]") {
    for (int k = 0; k < kNumShapeKinds; ++k) {
        RoomShape s;
        s.kind = static_cast<ShapeKind>(k);
        s.curvature = 0.6;
        INFO(toString(s.kind));
        auto m = buildRoomMesh(s, {24, 16, 14});
        checkClosedAndInward(*m);
        CHECK(m->contains(m->interiorPoint(), 0.5));
        CHECK(m->volume() > 0);
        double a = 0;
        for (double v : m->slotAreas()) a += v;
        CHECK(a == Approx(m->totalArea()));
        // A point outside the bounding box is placed back inside with the margin.
        const Vec3 p = m->placeInside({-5, -5, 30}, 0.3);
        CHECK(m->contains(p, 0.29));
        if (family(s.kind) != ShapeFamily::Revolved || s.kind == ShapeKind::Cylinder || s.kind == ShapeKind::Dome)
            CHECK_FALSE(m->featureEdges().empty());
        CHECK(shapeFromString(toString(s.kind)) == s.kind);
    }
}

TEST_CASE("Non-convex rooms block lines of sight", "[geometry]") {
    RoomShape s;
    s.kind = ShapeKind::ConcertHall;
    auto m = buildRoomMesh(s, {30, 20, 15});
    // Below and above the right balcony slab (at y = W - depth .. W).
    const double depth = std::clamp(0.12 * 20, 0.8, 3.0);
    RoomMesh const& mesh = *m;
    const double hw = 15 - 0.3 * 15; // rise limited to 30 %
    const double zb = hw * 0.4;
    CHECK(mesh.occluded({10, 20 - 0.5 * depth, zb - 0.5}, {10, 20 - 0.5 * depth, zb + 2.0}));
    CHECK_FALSE(mesh.occluded({10, 10, 1}, {12, 10, 5}));
}

// ---------------------------------------------------------------- acoustics on meshes
#include "space/acoustics/Analysis.h"
#include "space/acoustics/ImageSource.h"
#include "space/acoustics/RayTracer.h"
#include "space/acoustics/Simulator.h"

namespace {
SceneDesc meshTestScene(ShapeKind kind, const Vec3& size) {
    SceneDesc sc;
    sc.room.size = size;
    sc.shape.kind = kind;
    sc.shape.splayDeg = 0;
    sc.shape.ceilingTiltDeg = 0;
    for (int k = 0; k < 6; ++k) {
        sc.room.surfaces[static_cast<std::size_t>(k)].absorption = filledBands(0.05 + 0.04 * k);
        sc.room.surfaces[static_cast<std::size_t>(k)].scattering = filledBands(0.2);
    }
    sc.source.position = {0.3 * size.x, 0.4 * size.y, 0.35 * size.z};
    sc.receivers = {ReceiverDesc{"m", {0.7 * size.x, 0.55 * size.y, 0.4 * size.z}}};
    sc.simulation.rayCount = 20000;
    sc.simulation.threads = 2;
    return sc;
}
} // namespace

TEST_CASE("Mesh image sources reproduce the analytic shoebox image sources", "[geometry][acoustics]") {
    auto sc = meshTestScene(ShapeKind::Irregular, {7.3, 5.1, 3.2});
    const auto medium = computeMedium(sc.medium);
    auto mesh = buildRoomMesh(sc.shape, sc.room.size);
    auto ref = computeImageSources(sc.room, medium, sc.source.position, sc.receivers[0].position, 3);
    auto got = computeMeshImageSources(*mesh, sc.room.surfaces, medium, sc.source.position, sc.receivers[0].position, 3);
    // Equal times happen (symmetric images): compare in a fixed order.
    auto key = [](const Arrival& a) { return std::make_tuple(std::round(a.timeS * 1e9), std::round(a.imagePosition.x * 1e6),
                                                             std::round(a.imagePosition.y * 1e6), std::round(a.imagePosition.z * 1e6)); };
    auto byKey = [&](const Arrival& a, const Arrival& b) { return key(a) < key(b); };
    std::sort(ref.begin(), ref.end(), byKey);
    std::sort(got.begin(), got.end(), byKey);
    REQUIRE(got.size() == ref.size());
    for (std::size_t i = 0; i < ref.size(); ++i) {
        CHECK(got[i].timeS == Approx(ref[i].timeS).epsilon(1e-9));
        CHECK(got[i].order == ref[i].order);
        for (std::size_t b = 0; b < kNumBands; ++b) CHECK(got[i].amplitude[b] == Approx(ref[i].amplitude[b]).epsilon(1e-9));
        CHECK(static_cast<int>(got[i].reflectionPoints.size()) == got[i].order);
    }
}

TEST_CASE("Mesh ray tracing of a box agrees with the shoebox ray tracer", "[geometry][acoustics]") {
    auto sc = meshTestScene(ShapeKind::Irregular, {7.3, 5.1, 3.2});
    const auto medium = computeMedium(sc.medium);
    auto mesh = buildRoomMesh(sc.shape, sc.room.size);
    RayTraceStats st;
    const auto a = traceRays(sc, medium, 1.0, 0.4, 3);
    const auto b = traceRaysMesh(sc, *mesh, medium, 1.0, 0.4, 3, &st);
    CHECK(st.lostRays == 0);
    for (std::size_t band : {0u, 4u, 8u}) {
        double ea = 0, eb = 0;
        for (const auto& x : a[0].bins) ea += x[band];
        for (const auto& x : b[0].bins) eb += x[band];
        CHECK(eb == Approx(ea).epsilon(0.05));
    }
}

TEST_CASE("Every shape simulates, with decay close to the diffuse-field estimate for diffuse walls", "[geometry][acoustics]") {
    for (ShapeKind k : {ShapeKind::RoundedBox, ShapeKind::Irregular, ShapeKind::VaultedHall, ShapeKind::Tunnel, ShapeKind::Cathedral,
                        ShapeKind::ConcertHall, ShapeKind::IndustrialHall, ShapeKind::Cylinder, ShapeKind::Dome,
                        ShapeKind::Ellipsoid, ShapeKind::Sphere}) {
        INFO(toString(k));
        auto sc = meshTestScene(k, {16, 11, 9});
        sc.shape.splayDeg = 5;
        sc.shape.ceilingTiltDeg = 3;
        for (auto& s : sc.room.surfaces) { s.absorption = filledBands(0.15); s.scattering = filledBands(0.7); }
        sc.simulation.rayCount = 20000;
        const auto r = simulate(sc);
        REQUIRE(r.mesh);
        CHECK(r.rayStats.lostRays < 20);
        CHECK(r.modesApproximate);
        CHECK(r.volume == Approx(r.mesh->volume()));
        const auto dec = analyseDecay(r.receivers[0].ir, sc.sampleRate);
        const double eyr = eyringT60(r.volume, r.mesh->slotAreas(), r.room, r.medium, 4);
        CHECK(dec[4].t30S == Approx(eyr).epsilon(0.25));
        // The direct sound is the first arrival (line of sight is free here).
        REQUIRE_FALSE(r.receivers[0].arrivals.empty());
        CHECK(r.receivers[0].arrivals.front().order == 0);
    }
}

TEST_CASE("Scene JSON keeps the room shape", "[geometry]") {
    SceneDesc sc;
    sc.room.size = {20, 14, 12};
    sc.shape.kind = ShapeKind::Dome;
    sc.shape.vaultFraction = 0.6;
    sc.shape.curvature = 0.4;
    const auto back = sceneFromJson(sceneToJson(sc));
    CHECK(back.shape.kind == ShapeKind::Dome);
    CHECK(back.shape.vaultFraction == Approx(0.6));
    CHECK(back.shape.curvature == Approx(0.4));
    // Old scenes without a shape are boxes.
    const auto old = sceneFromJson(R"({"room": {"type": "shoebox", "dimensions": [5, 4, 3]}})");
    CHECK(old.shape.kind == ShapeKind::Box);
    CHECK_THROWS(sceneFromJson(R"({"room": {"type": "pyramid", "dimensions": [5, 4, 3]}})"));
}

TEST_CASE("A dome focuses: curved echoes arrive as discrete impulses", "[geometry][acoustics]") {
    // Source and receiver near the floor centre of a hemispherical dome: the dome returns the sound to
    // (almost) the same point at once, a strong focused echo at about 2 R / c.
    SceneDesc sc;
    sc.room.size = {16, 16, 8};
    sc.shape.kind = ShapeKind::Dome;
    sc.shape.vaultFraction = 1.0 - 1e-9; // whole height is the dome: a hemisphere of radius 8 m
    sc.shape.curvature = 1.0;
    for (auto& s : sc.room.surfaces) { s.absorption = filledBands(0.05); s.scattering = filledBands(0.05); }
    sc.source.position = {8, 8, 1.2};
    sc.receivers = {ReceiverDesc{"m", {8.6, 8, 1.2}}};
    sc.simulation.rayCount = 20000;
    sc.simulation.waveModel = false;
    sc.simulation.threads = 2;
    const auto r = simulate(sc);
    const auto& early = r.receivers[0].early;
    const double c = r.medium.speedOfSound.value;
    // Peak of the early part in the window of the focused echo (path ~ 2 * (8 - 1.2) .. 2 * 8 m).
    double peakEcho = 0, peakBefore = 0;
    for (std::size_t i = 0; i < early.size(); ++i) {
        const double t = static_cast<double>(i) / sc.sampleRate;
        if (t > 12.0 / c && t < 17.0 / c) peakEcho = std::max(peakEcho, std::abs(early[i]));
        if (t > 3.0 / c && t < 11.0 / c) peakBefore = std::max(peakBefore, std::abs(early[i]));
    }
    // Focusing: the echo from 8 m away is far stronger than a flat-mirror reflection (1 / 16 m).
    CHECK(peakEcho > 2.0 * (1.0 / 16.0));
    CHECK(peakEcho > 2.0 * peakBefore);
}
