#include "space/physics/Liquid.h"
#include "space/core/Constants.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace space {

namespace {

struct LiquidRow {
    double T, psat, rho, c, mu, kappa, cp, gamma, drhodp, dcdp;
};

#include "LiquidTables.inc"

template <std::size_t N>
constexpr std::pair<const LiquidRow*, std::size_t> table(const LiquidRow (&t)[N]) { return {t, N}; }

std::pair<const LiquidRow*, std::size_t> tableFor(Liquid l) {
    switch (l) {
        case Liquid::Water: return table(kWater);
        case Liquid::HeavyWater: return table(kHeavyWater);
        case Liquid::LiquidNitrogen: return table(kLiquidNitrogen);
        case Liquid::LiquidOxygen: return table(kLiquidOxygen);
        case Liquid::LiquidArgon: return table(kLiquidArgon);
        case Liquid::LiquidHelium: return table(kLiquidHelium);
        case Liquid::LiquidHydrogen: return table(kLiquidHydrogen);
        case Liquid::LiquefiedNaturalGas: return table(kLiquefiedNaturalGas);
        case Liquid::LiquefiedPetroleumGas: return table(kLiquefiedPetroleumGas);
        case Liquid::LiquidCarbonDioxide: return table(kLiquidCarbonDioxide);
        case Liquid::LiquidAmmonia: return table(kLiquidAmmonia);
        default: return {nullptr, 0};
    }
}

constexpr double K0 = constants::kelvinOffset;

// Temperature ranges of the tables (first/last row), typical temperature = room temperature or the normal
// boiling point at 101.325 kPa (CoolProp). CO2 has no liquid at 1 atm: -50 C (vapour pressure ~680 kPa).
const std::array<LiquidInfo, kNumLiquids> kInfo{{
    {"water", "Water", LiquidGroup::Water, LiquidData::EquationOfState, 273.66 - K0, 453.028 - K0, 20.0},
    {"sea_water", "Sea water", LiquidGroup::Water, LiquidData::Seawater, -2.0, 40.0, 15.0},
    {"heavy_water", "Heavy water (D2O)", LiquidGroup::Water, LiquidData::EquationOfState, 277.47 - K0, 453.0 - K0, 20.0},
    {"liquid_nitrogen", "Liquid nitrogen", LiquidGroup::LiquefiedGas, LiquidData::EquationOfState, 63.651 - K0, 103.747 - K0, 77.355 - K0},
    {"liquid_oxygen", "Liquid oxygen", LiquidGroup::LiquefiedGas, LiquidData::EquationOfState, 0, 0, 90.188 - K0},
    {"liquid_argon", "Liquid argon", LiquidGroup::LiquefiedGas, LiquidData::EquationOfState, 0, 0, 87.302 - K0},
    {"liquid_helium", "Liquid helium (He I)", LiquidGroup::LiquefiedGas, LiquidData::EquationOfState, 2.25 - K0, 0, 4.222 - K0},
    {"liquid_hydrogen", "Liquid hydrogen", LiquidGroup::LiquefiedGas, LiquidData::EquationOfState, 0, 0, 20.369 - K0},
    {"lng_methane", "LNG (liquid methane)", LiquidGroup::LiquefiedGas, LiquidData::EquationOfState, 0, 0, 111.667 - K0},
    {"lpg_propane", "LPG (liquid propane)", LiquidGroup::LiquefiedGas, LiquidData::EquationOfState, 0, 0, 231.036 - K0},
    {"liquid_carbon_dioxide", "Liquid carbon dioxide", LiquidGroup::LiquefiedGas, LiquidData::EquationOfState, 0, 0, -50.0},
    {"liquid_ammonia", "Liquid ammonia", LiquidGroup::LiquefiedGas, LiquidData::EquationOfState, 0, 0, 239.82 - K0},
    // Hopkins, Putterman, Kappus, Suslick, Camara, Phys. Rev. Lett. 95, 254301 (2005): 85 wt% H2SO4 at room
    // temperature, c = 1470 m/s, rho = 1800 kg/m^3. Range limited to room temperatures (no temperature data).
    {"sulfuric_acid_85", "Sulfuric acid 85 %", LiquidGroup::Acid, LiquidData::Fixed, 15.0, 30.0, 22.0},
    // Glacial acetic acid: c = 1173 m/s at 19.6 C (Engineering ToolBox, "Liquids - Speed of Sound"),
    // rho = 1049 kg/m^3 at 20 C, mu = 1.22 mPa s at 25 C (CRC Handbook values as quoted by Wikipedia).
    // Melting point 16.6 C.
    {"acetic_acid", "Glacial acetic acid", LiquidGroup::Acid, LiquidData::Fixed, 17.0, 30.0, 20.0},
}};

const LiquidInfo& rawInfo(Liquid l) { return kInfo[static_cast<std::size_t>(std::clamp(static_cast<int>(l), 0, kNumLiquids - 1))]; }

std::array<LiquidInfo, kNumLiquids> completedInfo() {
    auto a = kInfo;
    for (int i = 0; i < kNumLiquids; ++i) {
        const auto [t, n] = tableFor(static_cast<Liquid>(i));
        if (!t) continue;
        a[static_cast<std::size_t>(i)].minTemperatureC = t[0].T - K0;
        a[static_cast<std::size_t>(i)].maxTemperatureC = t[n - 1].T - K0;
    }
    return a;
}

LiquidRow interpolate(const LiquidRow* t, std::size_t n, double T) {
    if (T <= t[0].T) return t[0];
    if (T >= t[n - 1].T) return t[n - 1];
    std::size_t i = 1;
    while (i < n - 1 && t[i].T < T) ++i;
    const auto& a = t[i - 1];
    const auto& b = t[i];
    const double x = (T - a.T) / (b.T - a.T);
    auto mix = [x](double u, double v) { return u + x * (v - u); };
    // Vapour pressure: interpolate its logarithm (nearly linear in T over a table step).
    const double ps = std::exp(mix(std::log(std::max(a.psat, 1e-30)), std::log(std::max(b.psat, 1e-30))));
    return {T, ps, mix(a.rho, b.rho), mix(a.c, b.c), mix(a.mu, b.mu), mix(a.kappa, b.kappa), mix(a.cp, b.cp),
            mix(a.gamma, b.gamma), mix(a.drhodp, b.drhodp), mix(a.dcdp, b.dcdp)};
}

// Pure water viscosity, Pa s (Vogel equation fitted to IAPWS values, 0..100 C, within ~1 %): used for sea water.
double waterViscosity(double tC) { return 2.414e-5 * std::pow(10.0, 247.8 / (tC + K0 - 140.0)); }

} // namespace

namespace liquid {

const LiquidInfo& info(Liquid l) {
    static const auto all = completedInfo();
    return all[static_cast<std::size_t>(std::clamp(static_cast<int>(l), 0, kNumLiquids - 1))];
}

std::string id(Liquid l) { return rawInfo(l).id; }

bool fromId(const std::string& s, Liquid& out) {
    for (int i = 0; i < kNumLiquids; ++i)
        if (s == kInfo[static_cast<std::size_t>(i)].id) { out = static_cast<Liquid>(i); return true; }
    return false;
}

double seawaterSoundSpeed(double t, double s) {
    // UNESCO 1983 (Fofonoff & Millard), Chen & Millero 1977, terms at p = 0.
    const double cw = 1402.388 + t * (5.03711 + t * (-5.80852e-2 + t * (3.3420e-4 + t * (-1.47800e-6 + t * 3.1464e-9))));
    const double a = 1.389 + t * (-1.262e-2 + t * (7.164e-5 + t * (2.006e-6 + t * -3.21e-8)));
    const double b = -1.922e-2 - 4.42e-5 * t;
    const double d = 1.727e-3;
    return cw + a * s + b * s * std::sqrt(s) + d * s * s;
}

double seawaterDensity(double t, double s) {
    // EOS-80 one-atmosphere equation (Millero & Poisson 1981; UNESCO 1981).
    const double rw = 999.842594 + t * (6.793952e-2 + t * (-9.095290e-3 + t * (1.001685e-4 + t * (-1.120083e-6 + t * 6.536332e-9))));
    const double a = 8.24493e-1 + t * (-4.0899e-3 + t * (7.6438e-5 + t * (-8.2467e-7 + t * 5.3875e-9)));
    const double b = -5.72466e-3 + t * (1.0227e-4 - 1.6546e-6 * t);
    const double c = 4.8314e-4;
    return rw + a * s + b * s * std::sqrt(s) + c * s * s;
}

double seawaterFreezingPointC(double s) { return -0.0575 * s + 1.710523e-3 * s * std::sqrt(s) - 2.154996e-4 * s * s; }

double FrancoisGarrison::dbPerKm(double f) const {
    const double f2 = f * f;
    double a = waterA * f2;
    if (boricKHz > 0.0) a += boricA * boricKHz * f2 / (boricKHz * boricKHz + f2);
    if (mgso4KHz > 0.0) a += mgso4A * mgso4KHz * f2 / (mgso4KHz * mgso4KHz + f2);
    return a;
}

FrancoisGarrison francoisGarrison(double t, double s, double pH, double c) {
    FrancoisGarrison fg;
    const double theta = 273.0 + t;
    if (s > 0.0) {
        fg.boricA = 8.86 / c * std::pow(10.0, 0.78 * pH - 5.0);
        fg.boricKHz = 2.8 * std::sqrt(s / 35.0) * std::pow(10.0, 4.0 - 1245.0 / theta);
        fg.mgso4A = 21.44 * s / c * (1.0 + 0.025 * t);
        fg.mgso4KHz = 8.17 * std::pow(10.0, 8.0 - 1990.0 / theta) / (1.0 + 0.0018 * (s - 35.0));
    }
    fg.waterA = t <= 20.0 ? 4.937e-4 - 2.59e-5 * t + 9.11e-7 * t * t - 1.50e-8 * t * t * t
                          : 3.964e-4 - 1.146e-5 * t + 1.45e-7 * t * t - 6.5e-10 * t * t * t;
    return fg;
}

State properties(Liquid l, double tC, double p, double salinity) {
    State st;
    const auto& inf = info(l);
    double lo = inf.minTemperatureC, hi = inf.maxTemperatureC;
    if (l == Liquid::SeaWater) lo = std::max(lo, seawaterFreezingPointC(std::clamp(salinity, 0.0, 42.0)));
    if (tC < lo || tC > hi) { st.temperatureClamped = true; tC = std::clamp(tC, lo, hi); }
    st.temperatureK = tC + K0;
    st.pressurePa = p;

    const auto [t, n] = tableFor(l);
    if (t) {
        const auto r = interpolate(t, n, st.temperatureK);
        st.vapourPressurePa = r.psat;
        if (p < r.psat) { st.pressureRaised = true; st.pressurePa = r.psat; }
        // Compressed liquid: first-order correction from the saturation line (valid to ~1 MPa above it).
        const double dp = st.pressurePa - r.psat;
        st.density = r.rho + r.drhodp * dp;
        st.speedOfSound = r.c + r.dcdp * dp;
        st.viscosity = r.mu;
        st.thermalConductivity = r.kappa;
        st.cp = r.cp;
        st.gamma = r.gamma;
        return st;
    }
    if (l == Liquid::SeaWater) {
        const double s = std::clamp(salinity, 0.0, 42.0);
        st.speedOfSound = seawaterSoundSpeed(tC, s);
        st.density = seawaterDensity(tC, s);
        // Viscosity of sea water is ~5-10 % above pure water at S = 35 (estimate; only enters the report).
        st.viscosity = waterViscosity(tC) * (1.0 + 0.0025 * s);
        st.gamma = 1.0; // the measured absorption (Francois-Garrison) already contains all losses
        return st;
    }
    if (l == Liquid::SulfuricAcid85) {
        st.speedOfSound = 1470.0;
        st.density = 1800.0;
        st.viscosity = 0.025; // ~25 mPa s (same source; concentrated acid: 26.7 mPa s at 20 C)
        return st;
    }
    // Glacial acetic acid.
    st.speedOfSound = 1173.0;
    st.density = 1049.0;
    st.viscosity = 1.22e-3;
    return st;
}

} // namespace liquid
} // namespace space
