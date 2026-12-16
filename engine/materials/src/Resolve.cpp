#include "space/materials/Resolve.h"
#include "space/materials/MaterialModels.h"
#include <algorithm>
#include <cmath>

namespace space::materials {

namespace {

// Scale s so that the diffuse-field average of min(1, s h(u)) equals target.
double fitScale(const std::function<double(double)>& h, double target) {
    if (target <= 0.0) return 0.0;
    double lo = 0.0, hi = 1.0;
    auto avg = [&](double s) { return model::parisAverage([&](double u) { return std::min(1.0, s * h(u)); }); };
    while (avg(hi) < target && hi < 1e6) hi *= 2.0;
    for (int i = 0; i < 80; ++i) {
        const double mid = 0.5 * (lo + hi);
        if (avg(mid) < target) lo = mid; else hi = mid;
    }
    return 0.5 * (lo + hi);
}
} // namespace

ElasticWall elasticProperties(const MaterialDefinition& def) {
    // Typical values (density kg/m^3, longitudinal and shear wave speed m/s) of the material families:
    // steel from Evident (Olympus) "Material Sound Velocities" (steel 1020: 5890 m/s longitudinal) and
    // Kinsler et al., "Fundamentals of Acoustics", 4th ed., appendix A10 (shear 3200 m/s); glass, concrete,
    // stone, brick, wood (across the grain), gypsum and lime plaster: typical ranges of building materials,
    // our estimates within those ranges. All marked as estimates in the UI.
    struct Entry { const char* prefix; ElasticWall w; };
    static const Entry kTable[] = {
        {"concrete", {2300.0, 3700.0, 2200.0, false, "concrete"}},
        {"hard_average", {2000.0, 3200.0, 1900.0, false, "masonry"}},
        {"brick", {1800.0, 3000.0, 1750.0, false, "brick"}},
        {"stone_limestone", {2500.0, 4300.0, 2400.0, false, "limestone"}},
        {"stone_marble", {2700.0, 5800.0, 3200.0, false, "marble"}},
        {"ceramic_tiles", {2300.0, 4800.0, 2800.0, false, "ceramic"}},
        {"wood", {650.0, 1800.0, 600.0, false, "wood (across the grain)"}},
        {"acoustic_diffuser_qrd", {650.0, 1800.0, 600.0, false, "wood (across the grain)"}},
        {"glass", {2500.0, 5600.0, 3300.0, false, "glass"}},
        {"plaster_lime", {1600.0, 2600.0, 1500.0, false, "lime plaster"}},
        {"gypsum_board", {800.0, 2000.0, 1100.0, false, "gypsum board"}},
        {"gypsum_ceiling", {800.0, 2000.0, 1100.0, false, "gypsum board"}},
        {"metal", {7850.0, 5900.0, 3200.0, false, "steel"}},
    };
    for (const auto& e : kTable)
        if (def.id.rfind(e.prefix, 0) == 0) return e.w;
    // Everything else is porous or soft (textiles, foams, mineral wool, acoustic plaster, perforated
    // gypsum, carpets, audience, user-defined porous absorbers): soaked with the liquid.
    ElasticWall w;
    w.saturatedPorous = true;
    w.family = "porous (liquid-filled), concrete behind";
    return w;
}

MediumState referenceMedium() {
    MediumState s;
    s.type = MediumType::Air;
    s.temperatureC = 20.0;
    s.pressurePa = 101325.0;
    s.relativeHumidityPercent = 50.0;
    return s;
}

SurfaceMaterial resolve(const MaterialDefinition& def, const MediumProperties& medium, ResolvedInfo* info) {
    SurfaceMaterial out;
    out.name = def.id;
    ResolvedInfo inf;

    const double c = medium.speedOfSound.value;
    const double rhoC = medium.characteristicImpedance.value;
    const bool propagates = medium.propagates && c > 0.0 && rhoC > 0.0;

    // ---- Scattering ----
    for (std::size_t b = 0; b < kNumBands; ++b) {
        if (def.scattering.kind == ScatteringSpec::Kind::Table || !propagates) {
            out.scattering[b] = std::clamp(def.scattering.table[b], 0.0, 1.0);
            inf.scatteringOrigin[b] = def.scattering.kind == ScatteringSpec::Kind::Table ? def.scattering.tableOrigin[b] : DataOrigin::Estimate;
        } else {
            out.scattering[b] = model::roughnessScattering(bandCentreHz(b), def.scattering.rmsRoughnessM, c, def.scattering.minimum);
            inf.scatteringOrigin[b] = DataOrigin::Estimate;
        }
    }

    // ---- Absorption ----
    if (!propagates) {
        // Vacuum: nothing reflects because nothing propagates. Keep the table for display only.
        out.absorption = def.absorption.kind == AbsorptionSpec::Kind::Table ? def.absorption.table : filledBands(0.0);
        inf.absorptionOrigin = def.absorption.tableOrigin;
        if (info) *info = inf;
        return out;
    }

    if (medium.liquid) {
        // Elastic half-space against the liquid (SurfaceMaterial::HalfSpace).
        const ElasticWall w = elasticProperties(def);
        out.halfSpace.enabled = true;
        out.angleDependent = true; // evaluated per angle of incidence (absorptionAt uses halfSpace)
        out.halfSpace.densityRatio = w.density / medium.density.value;
        out.halfSpace.longitudinalRatio = w.longitudinal / c;
        out.halfSpace.shearRatio = w.shear / c;
        const double a = model::parisAverage([&](double u) { return SurfaceMaterial::halfSpaceAbsorption(out.halfSpace, u); });
        out.absorption = filledBands(a);
        inf.absorptionOrigin.fill(DataOrigin::Estimate);
        inf.notes.push_back(w.saturatedPorous
            ? "Porous or soft wall material in a liquid: it fills with the liquid and is treated as acoustically transparent; the concrete wall behind it reflects (estimate)."
            : "Wall in a liquid: reflection from the impedance of the material (typical density and wave speeds, estimate) against the liquid.");
        if (info) *info = inf;
        return out;
    }

    out.angleDependent = true;

    if (def.absorption.kind == AbsorptionSpec::Kind::Table) {
        const MediumProperties ref = computeMedium(referenceMedium());
        const double rhoCRef = ref.characteristicImpedance.value;
        const double ratio = rhoCRef / rhoC; // zeta_medium = zeta_ref * ratio
        const bool corrected = std::abs(ratio - 1.0) > 1e-3;
        for (std::size_t b = 0; b < kNumBands; ++b) {
            const double aRef = std::clamp(def.absorption.table[b], 0.0, 1.0);
            inf.absorptionOrigin[b] = def.absorption.tableOrigin[b];
            if (aRef <= 0.0) { out.absorption[b] = 0.0; out.angleModel[b].zeta = {1e12}; out.angleModel[b].scale = 0.0; continue; }
            const double zRef = model::realImpedanceForDiffuseAbsorption(aRef);
            const double zMed = zRef * ratio;
            const double target = std::min(1.0, aRef * model::diffuseAbsorptionReal(zMed) / model::diffuseAbsorptionReal(zRef));
            const auto h = [&](double u) { return model::absorptionAtAngle(zMed, u); };
            out.angleModel[b].zeta = {std::complex<double>(zMed, 0.0)};
            out.angleModel[b].scale = fitScale(h, target);
            out.absorption[b] = target;
            if (corrected && inf.absorptionOrigin[b] == DataOrigin::Literature) inf.absorptionOrigin[b] = DataOrigin::Estimate;
        }
        if (corrected)
            inf.notes.push_back("Absorption tables are measured in air; for this medium they are corrected with an equivalent wall impedance (estimate).");
    } else {
        // Layered absorber: average over five frequencies inside each octave for a smooth band value.
        bool inRange = true;
        constexpr double offsets[] = {-0.4, -0.2, 0.0, 0.2, 0.4};
        for (std::size_t b = 0; b < kNumBands; ++b) {
            double diffuse = 0.0;
            auto& am = out.angleModel[b];
            am.zeta.clear();
            am.scale = 1.0;
            for (double o : offsets) {
                const double f = bandCentreHz(b) * std::pow(2.0, o);
                bool ok = true;
                const auto z = model::layeredSurfaceImpedance(def.absorption.layers, f, medium.density.value, c, &ok);
                inRange &= ok;
                std::complex<double> zeta = z / rhoC;
                if (!std::isfinite(std::abs(zeta))) zeta = 1e12; // rigid backing only
                diffuse += model::parisAverage([&](double u) { return model::absorptionAtAngle(zeta, u); });
                am.zeta.push_back(zeta);
            }
            out.absorption[b] = diffuse / 5.0;
            inf.absorptionOrigin[b] = DataOrigin::Model;
        }
        if (!inRange)
            inf.notes.push_back("Porous-layer model (Miki) used outside its fitted range in some bands; values are less reliable there.");
        const MediumProperties ref = computeMedium(referenceMedium());
        if (std::abs(rhoC / ref.characteristicImpedance.value - 1.0) > 0.05)
            inf.notes.push_back("Porous-layer model was fitted in air; in other gases it is an estimate.");
    }
    if (info) *info = inf;
    return out;
}

} // namespace space::materials
