#include "space/physics/Medium.h"
#include "space/physics/Air.h"
#include "space/physics/ShoeboxRoom.h"
#include "space/core/Constants.h"
#include <algorithm>
#include <cmath>

namespace space {

namespace {
constexpr double R = constants::R;
constexpr double kP0 = constants::standardPressurePa;
constexpr double kNpToDb = 8.685889638065035; // 20 / ln 10

// Characteristic vibrational temperatures used by ISO 9613-1 for O2 and N2 (eq. 5).
constexpr double kThetaO2 = 2239.1;
constexpr double kThetaN2 = 3352.0;
// CO2: lowest (bending) mode, 667 cm^-1 -> 960 K; all CO2 vibrations relax through it.
constexpr double kThetaCO2Bend = 960.0;
// Pure dry CO2 at 20 C, 1 atm: relaxation frequency 1/(2 pi tau) ~ 30 kHz (Bass & Bauer 1972 / Shields 1967;
// consistent with the bulk viscosity mu_b = 5845e-5 Pa s at 300 K quoted by Cramer 2012).
constexpr double kCO2SelfFrequency293 = 30.0e3;
// 1 % water vapour raises it to ~2 MHz (same sources): water is ~6700x more efficient than CO2 itself.
constexpr double kCO2WaterFrequency293 = (2.0e6 - 0.99 * kCO2SelfFrequency293) / 0.01;

double einsteinHeatCapacity(double theta, double T) { // per mole of the molecule, J/(mol K)
    const double x = theta / T;
    if (x > 700.0) return 0.0;
    const double ex = std::exp(x);
    return R * x * x * ex / ((ex - 1.0) * (ex - 1.0));
}

// Millikan & White (1963) correlation for vibrational relaxation, p*tau in atm*s.
double millikanWhitePTau(double reducedMassAmu, double theta, double T) {
    const double A = 1.16e-3 * std::sqrt(reducedMassAmu) * std::pow(theta, 4.0 / 3.0);
    const double B = 0.015 * std::pow(reducedMassAmu, 0.25);
    return std::exp(A * (std::pow(T, -1.0 / 3.0) - B) - 18.42);
}

double co2ReducedMass(Gas partner) {
    const double a = gas::data(Gas::CarbonDioxide).molarMass * 1000.0;
    const double b = gas::data(partner).molarMass * 1000.0;
    return a * b / (a + b);
}

/** Relaxation frequency of CO2 vibration in the mixture (Hz), and whether partner data are measured. */
double co2RelaxationFrequency(const std::vector<GasFraction>& comp, double T, double p, bool& onlyMeasuredPartners) {
    const double selfRef = millikanWhitePTau(co2ReducedMass(Gas::CarbonDioxide), kThetaCO2Bend, 293.15);
    const double selfT = millikanWhitePTau(co2ReducedMass(Gas::CarbonDioxide), kThetaCO2Bend, T);
    double f = 0.0;
    onlyMeasuredPartners = true;
    for (const auto& c : comp) {
        double fj;
        if (c.gas == Gas::CarbonDioxide) {
            fj = kCO2SelfFrequency293 * selfRef / selfT;
        } else if (c.gas == Gas::WaterVapour) {
            fj = kCO2WaterFrequency293 * selfRef / selfT;
        } else {
            // Partner efficiency relative to CO2 itself from Millikan-White (estimate).
            fj = kCO2SelfFrequency293 * selfRef / millikanWhitePTau(co2ReducedMass(c.gas), kThetaCO2Bend, T);
            if (c.fraction > 0.01) onlyMeasuredPartners = false;
        }
        f += c.fraction * fj;
    }
    return f * p / kP0;
}

struct Mixture {
    std::vector<GasFraction> comp; // normalised, merged, includes water
    double M = 0, Cp = 0;          // kg/mol, J/(mol K)
};

double mixtureB(const std::vector<GasFraction>& comp, double T) {
    double B = 0.0;
    for (const auto& a : comp)
        for (const auto& b : comp) B += a.fraction * b.fraction * gas::crossVirial(a.gas, b.gas, T);
    return B;
}

void addComponent(std::vector<GasFraction>& v, Gas g, double x) {
    for (auto& c : v) if (c.gas == g) { c.fraction += x; return; }
    v.push_back({g, x});
}

} // namespace

MediumState MediumState::pure(Gas g) {
    MediumState s;
    if (g == Gas::Air) return s;
    s.type = MediumType::Mixture;
    s.composition = {{g, 1.0}};
    return s;
}

MediumState MediumState::ofLiquid(Liquid l) {
    MediumState s;
    s.type = MediumType::Liquid;
    s.liquid = l;
    s.temperatureC = liquid::info(l).typicalTemperatureC;
    return s;
}

double waterSaturationPressure(double T) {
    const double C = -6.8346 * std::pow(273.16 / T, 1.261) + 4.6151;
    return kP0 * std::pow(10.0, C);
}

double MediumProperties::amplitudeFactor(std::size_t band, double d) const {
    return std::pow(10.0, -attenuationDbPerM[band] * d / 20.0);
}

double MediumProperties::attenuationDbPerMAt(double f) const {
    if (!propagates) return 0.0;
    if (isoAir) return attenuationScale * air::iso9613AttenuationDbPerM(f, isoT, isoP, isoRh);
    const double c = speedOfSound.value;
    double np = classicalPerHz2 * f * f;
    for (const auto& r : relaxations)
        np += r.strength * constants::pi / c * f * f * r.frequencyHz / (r.frequencyHz * r.frequencyHz + f * f);
    return attenuationScale * kNpToDb * np;
}

std::string toString(MediumType t) {
    switch (t) {
        case MediumType::Vacuum: return "vacuum";
        case MediumType::Mixture: return "mixture";
        case MediumType::Liquid: return "liquid";
        default: return "air";
    }
}

bool mediumTypeFromString(const std::string& s, MediumType& out) {
    if (s == "air") { out = MediumType::Air; return true; }
    if (s == "vacuum") { out = MediumType::Vacuum; return true; }
    if (s == "mixture" || s == "gas") { out = MediumType::Mixture; return true; }
    if (s == "liquid") { out = MediumType::Liquid; return true; }
    return false;
}

namespace {

// Liquids (docs/medium-model.md, "Liquids"): density and speed of sound from reference equations of state
// (CoolProp tables), UNESCO formulas (sea water) or one published measurement (acids). Absorption:
//  - fresh, sea and heavy water: Francois & Garrison (1982), measured (pure-water term + boric acid and
//    MgSO4 relaxations of sea water). Heavy water: pure-water term scaled with the viscosity ratio (estimate).
//  - other liquids: classical absorption (shear viscosity, heat conduction) plus a bulk viscosity equal to
//    the shear viscosity (estimate: measured ratios of simple liquids are ~0.5..3).
// In the audio band every liquid absorbs very little over room distances: the character of a liquid room
// comes from its speed of sound (4x faster in water) and from how its impedance compares with the walls.
MediumProperties computeLiquid(const MediumState& st) {
    MediumProperties m;
    m.liquid = true;
    m.liquidKind = st.liquid;
    m.freeSurface = st.freeSurface;
    const auto& inf = liquid::info(st.liquid);
    if (!(st.pressurePa > 0.0) || !std::isfinite(st.temperatureC)) {
        m.propagates = false;
        m.addNote("medium.invalid_state", "Invalid medium state (non-positive temperature/pressure or humidity outside 0..100 %).");
        m.attenuationConfidence.fill(Confidence::OutOfRange);
        return m;
    }
    const auto ls = liquid::properties(st.liquid, st.temperatureC, st.pressurePa, st.salinityPsu);
    m.temperatureC = ls.temperatureK - constants::kelvinOffset;
    m.pressurePa = ls.pressurePa;
    const Confidence thermo = inf.data == LiquidData::Fixed ? Confidence::Estimated
                            : ls.temperatureClamped ? Confidence::OutOfRange : Confidence::Standard;
    const double c = ls.speedOfSound, rho = ls.density;
    m.speedOfSound = {c, thermo};
    m.density = {rho, thermo};
    m.characteristicImpedance = {rho * c, thermo};
    m.viscosity = {ls.viscosity, inf.data == LiquidData::EquationOfState ? Confidence::Standard : Confidence::Estimated};
    m.thermalConductivity = {ls.thermalConductivity, ls.thermalConductivity > 0 ? Confidence::Standard : Confidence::Estimated};
    m.specificHeatCp = {ls.cp, ls.cp > 0 ? Confidence::Standard : Confidence::Estimated};
    m.heatCapacityRatio = {ls.gamma, ls.cp > 0 ? Confidence::Standard : Confidence::Estimated};
    m.compressibility = {0.0, Confidence::Estimated};

    if (ls.temperatureClamped)
        m.addNote("liquid.temperature_clamped", "Temperature outside the range in which this liquid is modelled: the nearest limit is used.");
    if (ls.pressureRaised)
        m.addNote("liquid.pressure_raised", "Pressure below the vapour pressure (the liquid would boil): computed for a closed vessel at the vapour pressure.");
    if (st.liquid == Liquid::LiquidHelium)
        m.addNote("liquid.helium", "Liquid helium I (above 2.17 K). Superfluid helium II and its second sound are not modelled.");
    if (inf.data == LiquidData::Fixed)
        m.addNote("liquid.fixed_data", "Acid: one published measurement near room temperature; temperature and pressure dependence are not modelled (estimate).");
    if (st.liquid == Liquid::SeaWater)
        m.addNote("liquid.seawater", "Sea water: UNESCO 1983 sound speed and density, Francois-Garrison absorption (salinity and pH).");

    // ---- absorption ----
    const double tC = m.temperatureC;
    const double kDbKmToNp = 1.0 / 8.685889638065035e3; // dB/km -> Np/m
    if (st.liquid == Liquid::Water || st.liquid == Liquid::SeaWater || st.liquid == Liquid::HeavyWater) {
        const double s = st.liquid == Liquid::SeaWater ? std::clamp(st.salinityPsu, 0.0, 42.0) : 0.0;
        // Francois-Garrison is fitted for -2..22 C; above 40 C its pure-water term is extrapolated.
        auto fg = liquid::francoisGarrison(std::min(tC, 40.0), s, std::clamp(st.pH, 6.0, 9.0), c);
        double waterA = fg.waterA;
        if (tC > 40.0) waterA *= ls.viscosity / liquid::properties(Liquid::Water, 40.0, 101325.0, 0.0).viscosity;
        if (st.liquid == Liquid::HeavyWater)
            waterA *= ls.viscosity / liquid::properties(Liquid::Water, tC, ls.pressurePa, 0.0).viscosity;
        m.classicalPerHz2 = waterA * kDbKmToNp * 1e-6;
        if (fg.boricKHz > 0.0)
            m.relaxations.push_back({"Boric acid (sea water)", fg.boricKHz * 1e3, fg.boricA * c / (8.685889638065035e6 * constants::pi),
                                     Confidence::Estimated});
        if (fg.mgso4KHz > 0.0)
            m.relaxations.push_back({"Magnesium sulphate (sea water)", fg.mgso4KHz * 1e3, fg.mgso4A * c / (8.685889638065035e6 * constants::pi),
                                     Confidence::Estimated});
    } else {
        // alpha_classical = omega^2 / (2 rho c^3) (4/3 mu + mu_b + (gamma-1) kappa / cp), mu_b = mu (estimate).
        const double mu = ls.viscosity;
        const double thermal = ls.cp > 0.0 ? (ls.gamma - 1.0) * ls.thermalConductivity / ls.cp : 0.0;
        m.classicalPerHz2 = 4.0 * constants::pi * constants::pi / (2.0 * rho * c * c * c) * (4.0 / 3.0 * mu + mu + thermal);
    }
    for (std::size_t b = 0; b < kNumBands; ++b) {
        m.attenuationDbPerM[b] = m.attenuationDbPerMAt(bandCentreHz(b));
        m.attenuationConfidence[b] = ls.temperatureClamped ? Confidence::OutOfRange : Confidence::Estimated;
    }
    m.addNote("liquid.walls",
              "Liquid: walls reflect according to the impedance of the wall material (density, wave speeds) against the liquid; "
              "absorption tables measured in air are not used.");
    if (st.freeSurface)
        m.addNote("liquid.free_surface", "The ceiling is the free surface of the liquid: almost total reflection with inverted phase.");
    return m;
}

} // namespace

MediumProperties computeMedium(const MediumState& st, AbsorptionModel model) {
    if (st.type == MediumType::Liquid) return computeLiquid(st);
    MediumProperties m;
    m.temperatureC = st.temperatureC;
    m.pressurePa = st.pressurePa;
    auto invalid = [&](const std::string& key, const std::string& text) {
        m.propagates = false;
        m.addNote(key, text);
        m.speedOfSound = {0.0, Confidence::OutOfRange};
        m.density = {0.0, Confidence::OutOfRange};
        m.characteristicImpedance = {0.0, Confidence::OutOfRange};
        m.attenuationConfidence.fill(Confidence::OutOfRange);
        return m;
    };

    if (st.type == MediumType::Vacuum) {
        // Exact case: no medium, no acoustic wave. Not "very low pressure".
        m.propagates = false;
        m.speedOfSound = {0.0, Confidence::Analytic};
        m.density = {0.0, Confidence::Analytic};
        m.characteristicImpedance = {0.0, Confidence::Analytic};
        m.attenuationConfidence.fill(Confidence::Analytic);
        m.addNote("medium.vacuum", "Vacuum: sound does not propagate as an acoustic wave. The simulated path is silent.");
        return m;
    }

    const double T = st.temperatureC + constants::kelvinOffset;
    const double p = st.pressurePa;
    const double rh = st.relativeHumidityPercent;
    if (!(T > 0.0) || !(p > 0.0) || !(rh >= 0.0 && rh <= 100.0))
        return invalid("medium.invalid_state", "Invalid medium state (non-positive temperature/pressure or humidity outside 0..100 %).");

    // ---- composition: expand Air, normalise, add water vapour -----------------------------------
    std::vector<GasFraction> dry;
    const bool isAir = st.type == MediumType::Air;
    if (isAir) {
        dry.push_back({Gas::Air, 1.0});
    } else {
        for (const auto& c : st.composition) {
            if (!(c.fraction >= 0.0)) return invalid("medium.invalid_composition", "Invalid gas mixture (negative fraction).");
            if (c.gas == Gas::WaterVapour) continue; // water comes from the humidity setting only
            if (c.fraction > 0.0) addComponent(dry, c.gas, c.fraction);
        }
    }
    double sum = 0.0;
    for (const auto& c : dry) sum += c.fraction;
    if (!(sum > 0.0)) return invalid("medium.invalid_composition", "Invalid gas mixture (no components).");
    bool onlyAir = true;
    std::vector<GasFraction> comp;
    for (const auto& c : dry) {
        if (c.gas == Gas::Air) {
            for (const auto& a : gas::dryAirComposition) addComponent(comp, a.gas, c.fraction / sum * a.fraction);
        } else {
            onlyAir = false;
            addComponent(comp, c.gas, c.fraction / sum);
        }
    }
    const double psatW = waterSaturationPressure(T);
    double xw = rh / 100.0 * psatW / p;
    if (xw >= 0.999) {
        xw = 0.999;
        m.addNote("medium.boiling", "Water vapour pressure exceeds the gas pressure (water would boil): humidity is limited.");
    }
    if (xw > 0.0) {
        for (auto& c : comp) c.fraction *= (1.0 - xw);
        comp.push_back({Gas::WaterVapour, xw});
    }
    m.composition = comp;
    const bool useIso = onlyAir && model == AbsorptionModel::Auto;

    // ---- thermodynamics: ideal-gas heat capacities + second virial coefficient ---------------
    double M = 0.0, Cp = 0.0;
    for (const auto& c : comp) {
        M += c.fraction * gas::data(c.gas).molarMass;
        Cp += c.fraction * gas::cpMolar(c.gas, T);
    }
    const double Cv = Cp - R;
    const double g0 = Cp / Cv;
    const double hT = 0.5;
    const double B = mixtureB(comp, T);
    const double dB = (mixtureB(comp, T + hT) - mixtureB(comp, T - hT)) / (2 * hT);
    const double d2B = (mixtureB(comp, T + hT) - 2 * B + mixtureB(comp, T - hT)) / (hT * hT);
    const double betaA = 2 * B + 2 * (g0 - 1) * T * dB + (g0 - 1) * (g0 - 1) / g0 * T * T * d2B; // acoustic virial
    const double Z = 1.0 + B * p / (R * T);
    const double c2 = g0 * R * T / M * (1.0 + betaA * p / (R * T));
    if (!(c2 > 0.0) || !(Z > 0.2)) return invalid("medium.condensed", "The gas is far outside the gas phase at this temperature and pressure.");
    const double c = std::sqrt(c2);
    const double rho = p * M / (Z * R * T);

    // Validity of the thermodynamic model.
    bool condensed = false, nearCondensation = false;
    for (const auto& cc : comp) {
        if (cc.gas == Gas::WaterVapour) continue;
        const double ps = gas::saturationPressure(cc.gas, T);
        const double pi = cc.fraction * p;
        if (pi >= ps) condensed = true;
        else if (pi >= 0.5 * ps) nearCondensation = true;
    }
    const bool tOkThermo = T >= 200.0 && T <= 450.0;
    const bool pOkThermo = p <= 1.0e6 && std::abs(Z - 1.0) < 0.05;
    Confidence thermo = (tOkThermo && pOkThermo && !nearCondensation) ? Confidence::Analytic : Confidence::Estimated;
    if (condensed) {
        thermo = Confidence::OutOfRange;
        m.addNote("medium.condensation", "At this temperature and pressure a component of the gas would condense (liquefy). Values are not physical.");
    } else if (nearCondensation) {
        m.addNote("medium.near_condensation", "Close to condensation: real-gas effects are larger than the model assumes.");
    }
    if (!tOkThermo) m.addNote("medium.temperature_range", "Temperature outside 200..450 K: gas properties are extrapolated.");
    if (!pOkThermo) m.addNote("medium.pressure_range", "Pressure high enough for strong real-gas effects: values are approximate.");
    if (p < 1000.0) m.addNote("medium.low_pressure", "Very low pressure (< 1 kPa): absorption is very high; boundary-layer losses at walls are not modelled.");

    m.speedOfSound = {c, thermo};
    m.density = {rho, thermo};
    m.characteristicImpedance = {rho * c, thermo};
    m.heatCapacityRatio = {g0, thermo};
    m.molarMass = {M, Confidence::Analytic};
    m.compressibility = {Z, thermo};
    m.specificHeatCp = {Cp / M, thermo};

    // ---- transport: Chapman-Enskog pure gases, Wilke / Mason-Saxena mixing ---------------------
    const std::size_t n = comp.size();
    std::vector<double> mu(n), kap(n);
    for (std::size_t i = 0; i < n; ++i) { mu[i] = gas::viscosity(comp[i].gas, T); kap[i] = gas::thermalConductivity(comp[i].gas, T); }
    double muMix = 0.0, kMix = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        double den = 0.0;
        const double Mi = gas::data(comp[i].gas).molarMass;
        for (std::size_t j = 0; j < n; ++j) {
            const double Mj = gas::data(comp[j].gas).molarMass;
            const double a = 1.0 + std::sqrt(mu[i] / mu[j]) * std::pow(Mj / Mi, 0.25);
            den += comp[j].fraction * a * a / std::sqrt(8.0 * (1.0 + Mi / Mj));
        }
        muMix += comp[i].fraction * mu[i] / den;
        kMix += comp[i].fraction * kap[i] / den;
    }
    m.viscosity = {muMix, Confidence::Estimated};
    m.thermalConductivity = {kMix, Confidence::Estimated};

    // ---- absorption ---------------------------------------------------------------------------
    const double cpMass = Cp / M;
    // alpha_classical = omega^2 / (2 rho c^3) * (4/3 mu + (gamma-1) kappa / cp)
    m.classicalPerHz2 = 4.0 * constants::pi * constants::pi / (2.0 * rho * c * c * c) *
                        (4.0 / 3.0 * muMix + (g0 - 1.0) * kMix / cpMass);

    auto strengthFor = [&](double Ci) { // Ci: relaxing molar heat capacity of the mixture
        return ((Cp - Ci) / (Cv - Ci)) / g0 - 1.0;
    };
    double hPercent = 100.0 * xw;
    for (const auto& cc : comp) {
        const auto& d = gas::data(cc.gas);
        // Rotation: tau_rot = Z_rot * tau_c, tau_c = pi mu / (4 p) (Parker).
        if (d.shape != MoleculeShape::Monatomic && d.zRot298 > 0.0) {
            const double cvi = gas::cpMolar(cc.gas, T) - R;
            const double cRot = std::min(d.shape == MoleculeShape::Linear ? R : 1.5 * R, cvi - 1.5 * R);
            const double tau = gas::rotationalCollisionNumber(cc.gas, T) * constants::pi * muMix / (4.0 * p);
            m.relaxations.push_back({std::string(d.englishName) + " rotation", 1.0 / (2 * constants::pi * tau),
                                     strengthFor(cc.fraction * cRot), Confidence::Estimated});
        }
        // Vibration.
        const double tr = T / 293.15, pr = p / kP0;
        if (cc.gas == Gas::Oxygen) {
            const double fr = pr * (24.0 + 4.04e4 * hPercent * (0.02 + hPercent) / (0.391 + hPercent));
            m.relaxations.push_back({"Oxygen vibration", fr, strengthFor(cc.fraction * einsteinHeatCapacity(kThetaO2, T)),
                                     Confidence::Estimated});
        } else if (cc.gas == Gas::Nitrogen) {
            const double fr = pr * std::pow(tr, -0.5) * (9.0 + 280.0 * hPercent * std::exp(-4.170 * (std::pow(tr, -1.0 / 3.0) - 1.0)));
            m.relaxations.push_back({"Nitrogen vibration", fr, strengthFor(cc.fraction * einsteinHeatCapacity(kThetaN2, T)),
                                     Confidence::Estimated});
        } else if (cc.gas == Gas::CarbonDioxide) {
            bool measured = true;
            const double fr = co2RelaxationFrequency(comp, T, p, measured);
            const double ci = std::max(0.0, gas::cpMolar(Gas::CarbonDioxide, T) - 3.5 * R);
            m.relaxations.push_back({"Carbon dioxide vibration", fr, strengthFor(cc.fraction * ci), Confidence::Estimated});
            if (!measured && cc.fraction > 0.01)
                m.addNote("medium.co2_partner", "CO2 vibrational relaxation with this partner gas is estimated (Millikan-White), not measured.");
        }
    }

    if (useIso) {
        m.isoAir = true;
        m.isoT = T; m.isoP = p; m.isoRh = rh;
        const bool tOk = st.temperatureC >= -20.0 && st.temperatureC <= 50.0;
        const bool rhOk = rh >= 10.0 && rh <= 100.0;
        const bool pOk = p >= 50e3 && p <= 200e3;
        for (std::size_t b = 0; b < kNumBands; ++b) {
            const double f = bandCentreHz(b);
            m.attenuationDbPerM[b] = air::iso9613AttenuationDbPerM(f, T, p, rh);
            const bool fOk = f >= 50.0 && f <= 10000.0;
            m.attenuationConfidence[b] = (tOk && rhOk && pOk && fOk) ? Confidence::Standard : Confidence::Estimated;
        }
        if (!tOk) m.addNote("air.temperature_range", "Temperature outside ISO 9613-1 range (-20..50 C): air absorption is extrapolated.");
        if (!rhOk) m.addNote("air.humidity_range", "Relative humidity outside ISO 9613-1 range (10..100 %): air absorption is extrapolated.");
        if (!pOk) m.addNote("air.pressure_range", "Pressure outside 50..200 kPa: air absorption is extrapolated.");
        m.addNote("air.band_16k", "16 kHz band is above the 10 kHz limit of ISO 9613-1: its air absorption is extrapolated.");
    } else {
        for (std::size_t b = 0; b < kNumBands; ++b) {
            m.attenuationDbPerM[b] = m.attenuationDbPerMAt(bandCentreHz(b));
            m.attenuationConfidence[b] = condensed ? Confidence::OutOfRange : Confidence::Estimated;
        }
        m.addNote("medium.estimated_absorption",
                  "Gas absorption is computed from a physical model (classical + molecular relaxation), not a standard: estimated, typically within 20-30 %.");
    }
    if (condensed) m.attenuationConfidence.fill(Confidence::OutOfRange);
    return m;
}

double ShoeboxRoom::surfaceArea(int s) const {
    switch (s / 2) {
        case 0: return size.y * size.z;
        case 1: return size.x * size.z;
        default: return size.x * size.y;
    }
}

double ShoeboxRoom::totalSurfaceArea() const {
    double a = 0;
    for (int s = 0; s < 6; ++s) a += surfaceArea(s);
    return a;
}

bool ShoeboxRoom::contains(const Vec3& p, double m) const {
    return p.x > m && p.y > m && p.z > m && p.x < size.x - m && p.y < size.y - m && p.z < size.z - m;
}

double ShoeboxRoom::meanAbsorption(std::size_t b) const {
    double num = 0;
    for (int s = 0; s < 6; ++s) num += surfaceArea(s) * surfaces[s].absorption[b];
    return num / totalSurfaceArea();
}

} // namespace space
