#include "space/acoustics/Analysis.h"
#include "space/acoustics/Simulator.h"
#include "space/materials/MaterialLibrary.h"
#include "space/materials/MaterialModels.h"
#include "space/materials/Resolve.h"
#include "catch_amalgamated.hpp"
#include <cmath>
#include <set>

using namespace space;
using namespace space::materials;
using Catch::Approx;

namespace {
const MaterialDefinition& mat(const char* id) {
    const auto* m = MaterialLibrary::builtin().find(id);
    REQUIRE(m != nullptr);
    return *m;
}
MediumProperties referenceAir() { return computeMedium(referenceMedium()); }

// Helium at 20 C, 101.325 kPa from ideal-gas data (M = 4.0026 g/mol, gamma = 5/3), only rho and c
// matter for the materials. Built here so this test does not depend on the medium module's gases.
MediumProperties helium() {
    MediumProperties m = referenceAir();
    const double R = 8.314462618, T = 293.15, M = 4.0026e-3;
    m.density.value = 101325.0 * M / (R * T);
    m.speedOfSound.value = std::sqrt(5.0 / 3.0 * R * T / M);
    m.characteristicImpedance.value = m.density.value * m.speedOfSound.value;
    return m;
}
} // namespace

TEST_CASE("Built-in library: complete, documented, physically valid") {
    const auto& lib = MaterialLibrary::builtin();
    REQUIRE(lib.all().size() >= 30);
    std::set<std::string> ids, categories;
    for (const auto& m : lib.all()) {
        INFO(m.id);
        REQUIRE(ids.insert(m.id).second);
        categories.insert(m.category);
        REQUIRE(!m.namePl.empty());
        REQUIRE(!m.absorptionSource.empty());
        REQUIRE(!m.scatteringSource.empty());
        const auto r = resolve(m, referenceAir());
        for (std::size_t b = 0; b < kNumBands; ++b) {
            REQUIRE(r.absorption[b] >= 0.0); REQUIRE(r.absorption[b] <= 1.0);
            REQUIRE(r.scattering[b] >= 0.0); REQUIRE(r.scattering[b] <= 1.0);
        }
        // No flat (frequency-independent) absorption for a whole material.
        double lo = 1, hi = 0;
        for (double a : r.absorption) { lo = std::min(lo, a); hi = std::max(hi, a); }
        REQUIRE(hi > lo);
    }
    // Every category of the specification is present.
    for (const char* c : {"Beton", "Cegła", "Kamień", "Drewno", "Szkło", "Tynk", "Gips", "Metal", "Dywan", "Zasłony",
                          "Tkanina", "Materiały akustyczne", "Pianka absorpcyjna"})
        REQUIRE(categories.count(c) == 1);
}

TEST_CASE("Table materials reproduce the published values in the reference medium") {
    const auto& m = mat("carpet_cotton"); // 125..8k given: 0.07 0.31 0.49 0.81 0.66 0.54 0.48
    ResolvedInfo info;
    const auto r = resolve(m, referenceAir(), &info);
    const double expected[] = {0.07, 0.07, 0.31, 0.49, 0.81, 0.66, 0.54, 0.48, 0.48};
    for (std::size_t b = 0; b < kNumBands; ++b) REQUIRE(r.absorption[b] == Approx(expected[b]).margin(1e-6));
    REQUIRE(info.absorptionOrigin[0] == DataOrigin::Extrapolated);
    REQUIRE(info.absorptionOrigin[3] == DataOrigin::Literature);
    REQUIRE(info.absorptionOrigin[8] == DataOrigin::Extrapolated);
}

TEST_CASE("Angular absorption table averages to the diffuse-field value (Paris)") {
    for (const char* id : {"concrete_rough", "carpet_cotton", "acoustic_panel", "foam_pu_50mm", "foam_pu_50mm_gap"}) {
        const auto r = resolve(mat(id), referenceAir());
        REQUIRE(r.angleDependent);
        for (std::size_t b = 0; b < kNumBands; ++b) {
            const double avg = model::parisAverage([&](double u) { return r.absorptionAt(b, u); });
            INFO(id << " band " << kBandNames[b]);
            REQUIRE(avg == Approx(r.absorption[b]).epsilon(0.01).margin(1e-4));
        }
    }
}

TEST_CASE("Real-impedance model: closed form, optimum and inversion") {
    // Closed form agrees with numerical Paris integration.
    for (double z : {1.0, 2.0, 10.0, 100.0}) {
        const double num = model::parisAverage([&](double u) { return model::absorptionAtAngle({z, 0.0}, u); });
        REQUIRE(model::diffuseAbsorptionReal(z) == Approx(num).epsilon(1e-6));
    }
    // Known maximum of diffuse absorption for a real impedance: about 0.951 at zeta about 1.6.
    REQUIRE(model::maximumDiffuseAbsorptionReal() == Approx(0.951).margin(0.002));
    REQUIRE(model::optimumRealImpedance() == Approx(1.57).margin(0.05));
    for (double a : {0.01, 0.05, 0.3, 0.8, 0.94}) {
        const double z = model::realImpedanceForDiffuseAbsorption(a);
        REQUIRE(model::diffuseAbsorptionReal(z) == Approx(a).epsilon(1e-6));
    }
}

TEST_CASE("Angle dependence of a locally reacting hard wall") {
    // Real impedance zeta >> 1: alpha(u) = 4 zeta u / (zeta u + 1)^2 is zero at exact grazing,
    // reaches 1 at u = 1/zeta (near grazing) and is about 4/zeta at normal incidence
    // (Kuttruff, Room Acoustics, ch. 2).
    const auto r = resolve(mat("concrete_rough"), referenceAir());
    for (std::size_t b = 0; b < kNumBands; ++b) {
        const double zeta = r.angleModel[b].zeta.at(0).real();
        REQUIRE(zeta > 10.0);
        REQUIRE(r.absorptionAt(b, 0.0) == Approx(0.0).margin(1e-12));
        REQUIRE(r.absorptionAt(b, 1.0 / zeta) == Approx(1.0).margin(1e-6));
        REQUIRE(r.absorptionAt(b, 1.0) == Approx(4.0 * zeta / ((zeta + 1.0) * (zeta + 1.0))).epsilon(1e-4)); // scale fitted to 1e-5
        REQUIRE(r.absorptionAt(b, 1.0) < r.absorption[b]); // normal incidence below the diffuse-field value
    }
}

TEST_CASE("Layer model: lossless air gap does not absorb; porous layer does") {
    const auto air = referenceAir();
    const double rho = air.density.value, c = air.speedOfSound.value;
    const std::vector<Layer> gap{{Layer::Type::Gas, 0.1, 0.0}};
    for (double f : {100.0, 500.0, 2000.0}) {
        const auto z = model::layeredSurfaceImpedance(gap, f, rho, c);
        REQUIRE(std::abs(z.real()) < 1e-6 * std::abs(z.imag()));          // purely reactive
        REQUIRE(model::absorptionAtAngle(z / (rho * c), 1.0) == Approx(0.0).margin(1e-9));
        // Quarter-wavelength resonance of the cavity: impedance zero at f = c / (4 d).
    }
    const auto zq = model::layeredSurfaceImpedance(gap, c / 0.4, rho, c);
    REQUIRE(std::abs(zq) < 1e-6 * rho * c);

    // A 50 mm porous layer absorbs little at 63 Hz and a lot at 2 kHz (well-known behaviour of
    // porous absorbers: effective once the thickness approaches a quarter wavelength).
    const auto r = resolve(mat("foam_pu_50mm"), air);
    REQUIRE(r.absorption[0] < 0.1);
    REQUIRE(r.absorption[5] > 0.8);
    for (std::size_t b = 1; b <= 5; ++b) REQUIRE(r.absorption[b] > r.absorption[b - 1]);
    // The same layer with an air gap behind it absorbs more at low frequencies.
    const auto g = resolve(mat("foam_pu_50mm_gap"), air);
    REQUIRE(g.absorption[1] > 1.5 * r.absorption[1]);
    REQUIRE(g.absorption[2] > r.absorption[2]);
}

TEST_CASE("Miki model matches the Delany-Bazley model within the fitted range") {
    // Both are fits to the same kind of data; at X = 0.1 they agree within a few percent.
    const double rho = 1.204, c = 343.2, sigma = 10000.0, f = 1000.0;
    const auto m = model::mikiPorous(f, sigma, rho, c);
    const double X = rho * f / sigma;
    const std::complex<double> zDB = rho * c * std::complex<double>(1.0 + 0.0571 * std::pow(X, -0.754), -0.087 * std::pow(X, -0.732));
    REQUIRE(m.inRange);
    REQUIRE(m.zc.real() == Approx(zDB.real()).epsilon(0.08));
    REQUIRE(m.zc.imag() == Approx(zDB.imag()).epsilon(0.15));
}

TEST_CASE("The medium changes how materials behave") {
    const auto air = referenceAir(), he = helium();
    REQUIRE(he.characteristicImpedance.value < 0.45 * air.characteristicImpedance.value);
    // Massive walls: a lower rho c means a larger impedance mismatch, so less absorption.
    const auto cAir = resolve(mat("concrete_rough"), air), cHe = resolve(mat("concrete_rough"), he);
    for (std::size_t b = 0; b < kNumBands; ++b) REQUIRE(cHe.absorption[b] < 0.6 * cAir.absorption[b]);
    // Roughness scattering depends on the wavelength: with ~2.9x faster sound in helium, a surface
    // scatters like at a ~2.9x lower frequency in air.
    const auto sAir = resolve(mat("curtain_folded"), air), sHe = resolve(mat("curtain_folded"), he);
    REQUIRE(sHe.scattering[5] < sAir.scattering[5]);
    const double h = mat("curtain_folded").scattering.rmsRoughnessM;
    for (std::size_t b = 0; b < kNumBands; ++b)
        REQUIRE(sHe.scattering[b] == Approx(model::roughnessScattering(bandCentreHz(b) * air.speedOfSound.value / he.speedOfSound.value,
                                                                      h, air.speedOfSound.value, 0.05)).epsilon(1e-9));
    // Porous layer: in helium the quarter wavelength is ~3x longer, so 50 mm absorbs less at 500 Hz.
    const auto fAir = resolve(mat("foam_pu_50mm"), air), fHe = resolve(mat("foam_pu_50mm"), he);
    REQUIRE(fHe.absorption[3] < fAir.absorption[3]);
}

TEST_CASE("Scattering from roughness grows with frequency and stays within its limits") {
    const double c = 343.0;
    double prev = 0.0;
    for (std::size_t b = 0; b < kNumBands; ++b) {
        const double s = model::roughnessScattering(bandCentreHz(b), 0.01, c, 0.05);
        REQUIRE(s >= prev);
        REQUIRE(s >= 0.05);
        REQUIRE(s <= 0.99);
        prev = s;
    }
    REQUIRE(model::roughnessScattering(1000.0, 0.0, c, 0.05) == Approx(0.05));
}

TEST_CASE("User materials: JSON round trip and validation") {
    MaterialDefinition m = mat("foam_pu_50mm_gap");
    m.id = "my_absorber";
    m.namePl = "Mój absorber";
    m.userDefined = true;
    m.absorption.layers[0].flowResistivity = 25000.0;
    const auto back = materialFromJson(materialToJson(m));
    REQUIRE(back.id == "my_absorber");
    REQUIRE(back.namePl == "Mój absorber");
    REQUIRE(back.absorption.kind == AbsorptionSpec::Kind::Layers);
    REQUIRE(back.absorption.layers.size() == 2);
    REQUIRE(back.absorption.layers[0].flowResistivity == Approx(25000.0));

    MaterialLibrary lib;
    lib.add(back);
    lib.add(mat("carpet_cotton"));
    const auto lib2 = MaterialLibrary::fromJson(lib.toJson(), true);
    REQUIRE(lib2.all().size() == 2);
    const auto a = resolve(*lib2.find("carpet_cotton"), referenceAir());
    const auto b = resolve(mat("carpet_cotton"), referenceAir());
    for (std::size_t k = 0; k < kNumBands; ++k) REQUIRE(a.absorption[k] == Approx(b.absorption[k]));

    REQUIRE_THROWS(materialFromJson(R"({"id":"x","absorption":{"values":[1.5]},"scattering":{"rms_roughness_m":0.001}})"));
    REQUIRE_THROWS(materialFromJson(R"({"id":"bad id","absorption":{"values":[0.1]},"scattering":{"rms_roughness_m":0.001}})"));
}

TEST_CASE("Scene JSON: materials by id, inline, and round trip") {
    const auto s = sceneFromJson(R"({
        "room": {"type": "shoebox", "dimensions": [8, 6, 3]},
        "surfaces": {"all": {"material": "plaster_lime"}, "floor": {"material": "carpet_tufted"},
                     "ceiling": {"material": {"id": "own", "name_pl": "Własny", "absorption": {"from_hz": 125, "values": [0.2,0.3,0.4,0.5,0.6,0.7]}, "scattering": {"rms_roughness_m": 0.002}}}}
    })");
    REQUIRE(s.materials[0]->id == "plaster_lime");
    REQUIRE(s.materials[4]->id == "carpet_tufted");
    REQUIRE(s.materials[5]->id == "own");
    const auto t = sceneFromJson(sceneToJson(s));
    for (int k = 0; k < 6; ++k) REQUIRE(t.materials[k]->id == s.materials[k]->id);
    REQUIRE(t.materials[5]->absorption.table[3] == Approx(0.4));
    REQUIRE_THROWS(sceneFromJson(R"({"room": {"type": "shoebox", "dimensions": [8, 6, 3]}, "surfaces": {"all": {"material": "no_such"}}})"));
}

namespace {
SceneDesc materialRoom(const char* walls, const char* floor, const char* ceiling) {
    SceneDesc s;
    s.room.size = {10.0, 8.0, 5.0};
    for (int k = 0; k < 4; ++k) s.materials[k] = mat(walls);
    s.materials[4] = mat(floor);
    s.materials[5] = mat(ceiling);
    s.source.position = {2.5, 3.0, 1.6};
    s.receivers = {ReceiverDesc{"L", {7.0, 4.8, 1.7}}};
    s.simulation.rayCount = 40000;
    return s;
}
} // namespace

namespace {
// T30 of the ray-traced energy histogram of one band (Schroeder integration, -5..-35 dB).
double histogramT30(const EnergyHistogram& h, std::size_t b) {
    std::vector<double> e(h.bins.size());
    double acc = 0;
    for (std::size_t i = e.size(); i-- > 0;) { acc += h.bins[i][b]; e[i] = acc; }
    std::size_t i5 = 0, i35 = 0;
    for (std::size_t i = 0; i < e.size(); ++i) {
        const double db = 10.0 * std::log10(e[i] / e[0]);
        if (!i5 && db <= -5.0) i5 = i;
        if (db <= -35.0) { i35 = i; break; }
    }
    return 2.0 * static_cast<double>(i35 - i5) * h.binWidthS;
}
} // namespace

TEST_CASE("Simulated reverberation with library materials agrees with Sabine/Eyring") {
    // 1) A room with evenly low absorption: the field is close to diffuse even with smooth surfaces.
    // 2) Strongly absorbing, angle-dependent materials with scattering raised to 0.8: checks that the
    //    angle-dependent absorption used by the ray tracer carries the same diffuse-field energy loss
    //    as the coefficients used by Eyring/Sabine (Paris consistency inside the simulation).
    // Tolerance: T30 within 0.9 x Eyring .. 1.15 x Sabine.
    struct Case { const char* walls; const char* floor; const char* ceiling; bool forceDiffuse; };
    for (const Case c : {Case{"plaster_lime", "wood_stage_floor", "plaster_lime", false},
                         Case{"curtain_cotton", "carpet_cotton", "plaster_acoustic", true},
                         Case{"brick_deep_joints", "carpet_tufted", "acoustic_ceiling_tile", true}}) {
        auto s = materialRoom(c.walls, c.floor, c.ceiling);
        if (c.forceDiffuse) {
            s.room = resolveRoom(s, computeMedium(s.medium));
            for (auto& m : s.materials) m.reset();
            for (auto& w : s.room.surfaces) w.scattering = filledBands(0.8);
        }
        const auto r = simulate(s);
        for (std::size_t b = 3; b <= 6; ++b) {
            const double ey = eyringT60(r.room, r.medium, b), sa = sabineT60(r.room, r.medium, b);
            const double t = histogramT30(r.receivers[0].histogram, b);
            INFO(c.walls << " band=" << kBandNames[b] << " T30=" << t << " Eyring=" << ey << " Sabine=" << sa);
            REQUIRE(t > 0.9 * ey);
            REQUIRE(t < 1.15 * sa);
        }
    }
}

TEST_CASE("Uneven absorption with smooth walls decays slower than Eyring; scattering shortens it") {
    // Absorbing floor and ceiling, smooth reflective walls: sound travelling horizontally between the
    // walls hardly meets the absorbers, so the late decay is longer than the diffuse-field estimate
    // (a known limit of Sabine/Eyring, e.g. Kuttruff, Room Acoustics, ch. 5). With strong scattering
    // on every surface the field becomes diffuse again and the decay gets close to Eyring.
    const auto s = materialRoom("brick_deep_joints", "carpet_tufted", "acoustic_ceiling_tile");
    const auto r = simulate(s);
    SceneDesc diffuse = s;
    diffuse.room = r.room;
    for (auto& m : diffuse.materials) m.reset();
    for (auto& w : diffuse.room.surfaces) w.scattering = filledBands(0.8);
    const auto rd = simulate(diffuse);
    for (std::size_t b = 4; b <= 6; ++b) {
        const double ey = eyringT60(r.room, r.medium, b), sa = sabineT60(r.room, r.medium, b);
        const double tSpecular = histogramT30(r.receivers[0].histogram, b);
        const double tDiffuse = histogramT30(rd.receivers[0].histogram, b);
        INFO("band=" << kBandNames[b] << " T30 smooth=" << tSpecular << " T30 scattering=" << tDiffuse << " Eyring=" << ey << " Sabine=" << sa);
        REQUIRE(tSpecular > 1.3 * ey);
        REQUIRE(tDiffuse < 0.8 * tSpecular);
    }
}

TEST_CASE("Changing a material audibly changes the reverberation") {
    const auto hard = simulate(materialRoom("concrete_smooth", "concrete_smooth", "concrete_smooth"));
    const auto soft = simulate(materialRoom("brick_deep_joints", "carpet_tufted", "acoustic_ceiling_tile"));
    const auto dh = analyseDecay(hard.receivers[0].ir, 48000.0), ds = analyseDecay(soft.receivers[0].ir, 48000.0);
    for (std::size_t b = 4; b <= 6; ++b) REQUIRE(ds[b].t30S < 0.3 * dh[b].t30S);
    // Carpet absorbs highs much more than lows: the soft room's decay is frequency dependent.
    REQUIRE(ds[2].t30S > 1.3 * ds[5].t30S);
}

TEST_CASE("Image sources use angle-dependent absorption") {
    // The first-order floor reflection must carry exactly the absorption of its own angle:
    // near-normal for a short source-receiver distance, near-grazing for a long one.
    SceneDesc s;
    s.room.size = {30.0, 10.0, 5.0};
    s.materials[4] = mat("carpet_cotton");
    const auto air = referenceAir();
    const auto room = resolveRoom(s, air);
    REQUIRE(room.surfaces[4].angleDependent);
    auto floorRefl = [&](const Vec3& src, const Vec3& rcv) {
        for (const auto& x : computeImageSources(room, air, src, rcv, 1))
            if (x.order == 1 && std::abs(x.imagePosition.z + src.z) < 1e-9) return x;
        FAIL("no floor reflection");
        return Arrival{};
    };
    const std::size_t b = 4;
    for (const auto& [src, rcv] : {std::pair<Vec3, Vec3>{{15.0, 5.0, 1.5}, {15.5, 5.0, 1.5}},
                                   std::pair<Vec3, Vec3>{{2.0, 5.0, 1.5}, {28.0, 5.0, 1.5}}}) {
        const auto a = floorRefl(src, rcv);
        const double u = (src.z + rcv.z) / a.distanceM;
        const double expected = air.amplitudeFactor(b, a.distanceM) / a.distanceM
                              * std::sqrt((1.0 - room.surfaces[4].absorptionAt(b, u)) * (1.0 - room.surfaces[4].scattering[b]));
        REQUIRE(a.amplitude[b] == Approx(expected).epsilon(1e-9));
    }
    // ...and the two angles really differ for this material.
    REQUIRE(std::abs(room.surfaces[4].absorptionAt(b, 0.115) - room.surfaces[4].absorptionAt(b, 0.986)) > 0.1);
}

TEST_CASE("Impulse response is long enough for the real decay (no cut tail)") {
    // Default plugin room: plasterboard walls, wooden floor, absorbing ceiling. Smooth walls and an
    // absorbing ceiling make the decay much longer than Eyring predicts; the IR must still contain
    // the whole decay down to -60 dB in every band.
    SceneDesc s;
    s.room.size = {8.0, 6.0, 3.5};
    for (int k = 0; k < 4; ++k) s.materials[k] = mat("gypsum_board");
    s.materials[4] = mat("wood_stage_floor");
    s.materials[5] = mat("acoustic_ceiling_tile");
    s.source.position = {2.0, 3.0, 1.6};
    s.receivers = {ReceiverDesc{"L", {5.6, 3.2, 1.6}}, ReceiverDesc{"R", {5.6, 2.8, 1.6}}};
    s.simulation.rayCount = 30000;
    const auto r = simulate(s);
    double eyMax = 0.0;
    for (std::size_t b = 0; b < kNumBands; ++b) eyMax = std::max(eyMax, eyringT60(r.room, r.medium, b));
    for (const auto& rr : r.receivers) {
        const auto d = analyseDecay(rr.ir, s.sampleRate);
        for (std::size_t b = 1; b < kNumBands; ++b) {
            INFO("receiver " << rr.name << " band " << kBandNames[b] << " T30=" << d[b].t30S << " IR length=" << r.lengthS
                 << " Eyring max=" << eyMax);
            REQUIRE(std::isfinite(d[b].t30S));
            REQUIRE(r.lengthS > d[b].t30S); // at least one full T60 of the simulated decay fits
            // The simulated late energy has decayed by 60 dB before the IR ends.
            REQUIRE(decayTimeToLevel(rr.histogram, -60.0) >= 0.0);
            REQUIRE(decayTimeToLevel(rr.histogram, -60.0) <= r.lengthS);
        }
        // The last 50 ms of the IR hold almost nothing: < -50 dB of the total energy.
        const auto n = rr.ir.size(), tail = static_cast<std::size_t>(0.05 * s.sampleRate);
        double all = 0, end = 0;
        for (std::size_t i = 0; i < n; ++i) { all += rr.ir[i] * rr.ir[i]; if (i >= n - tail) end += rr.ir[i] * rr.ir[i]; }
        REQUIRE(10.0 * std::log10(end / all) < -50.0);
    }
    REQUIRE(r.lengthS > 1.4 * eyMax + 0.1); // the old Eyring-based length was too short here
}
