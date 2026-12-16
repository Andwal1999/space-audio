#pragma once
#include <string>

namespace space {

/**
 * Liquids the engine can fill a room with (MediumType::Liquid). Three groups:
 *  - water: fresh water, sea water (salinity, pH), heavy water;
 *  - liquefied gases: N2, O2, Ar, He, H2, LNG (methane), LPG (propane), CO2, ammonia;
 *  - acids: sulfuric acid 85 %, glacial acetic acid.
 * Sources and validity per liquid: docs/medium-model.md, section "Liquids".
 */
enum class Liquid : int {
    Water = 0, SeaWater, HeavyWater,
    LiquidNitrogen, LiquidOxygen, LiquidArgon, LiquidHelium, LiquidHydrogen,
    LiquefiedNaturalGas, LiquefiedPetroleumGas, LiquidCarbonDioxide, LiquidAmmonia,
    SulfuricAcid85, AceticAcid
};
inline constexpr int kNumLiquids = 14;

enum class LiquidGroup { Water, LiquefiedGas, Acid };

/** Kind of property data behind a liquid. */
enum class LiquidData {
    EquationOfState, ///< reference equation of state (CoolProp tables along the saturation line)
    Seawater,        ///< UNESCO 1983 formulas (Chen-Millero sound speed, EOS-80 density), Francois-Garrison absorption
    Fixed            ///< single published measurement near room temperature; no temperature dependence known
};

struct LiquidInfo {
    const char* id;          ///< stable identifier for scene files and presets ("water", "liquid_nitrogen", ...)
    const char* englishName;
    LiquidGroup group;
    LiquidData data;
    double minTemperatureC;  ///< lowest temperature of the modelled liquid range
    double maxTemperatureC;  ///< highest (vapour pressure 1 MPa, 97 % of the critical temperature, or end of the data)
    double typicalTemperatureC; ///< default for UIs: room temperature or the normal boiling point
};

namespace liquid {

const LiquidInfo& info(Liquid l);
std::string id(Liquid l);
bool fromId(const std::string& s, Liquid& out);

/** Thermodynamic and transport state of the liquid at (T, p). */
struct State {
    double temperatureK = 293.15;
    double pressurePa = 101325.0;      ///< pressure actually used (raised to the vapour pressure if needed)
    double vapourPressurePa = 0.0;     ///< 0 where not modelled (acids, sea water)
    double density = 0.0;              ///< kg/m^3
    double speedOfSound = 0.0;         ///< m/s
    double viscosity = 0.0;            ///< shear viscosity, Pa s
    double thermalConductivity = 0.0;  ///< W/(m K); 0 = unknown (thermal losses neglected)
    double cp = 0.0;                   ///< J/(kg K); 0 = unknown
    double gamma = 1.0;                ///< cp / cv
    bool temperatureClamped = false;   ///< requested temperature outside the modelled range
    bool pressureRaised = false;       ///< requested pressure below the vapour pressure: the liquid would boil
};

/**
 * Properties at temperature T and pressure p. Temperatures outside the liquid range are clamped to it;
 * pressures below the vapour pressure are raised to it (a closed, pressurised vessel). Both are flagged.
 */
State properties(Liquid l, double temperatureC, double pressurePa, double salinityPsu);

/** Sea water (UNESCO 1983, p = 0 dbar): Chen & Millero (1977) sound speed, m/s. T in C (IPTS-68), S in PSU. */
double seawaterSoundSpeed(double temperatureC, double salinityPsu);
/** Sea water density at atmospheric pressure, EOS-80 (Millero & Poisson 1981), kg/m^3. */
double seawaterDensity(double temperatureC, double salinityPsu);
/** Freezing point of sea water at atmospheric pressure (UNESCO 1983, Millero 1978), C. */
double seawaterFreezingPointC(double salinityPsu);

/**
 * Francois & Garrison (1982) absorption of sea water, dB/km, f in kHz, depth 0:
 * boric acid relaxation + magnesium sulphate relaxation + pure-water viscous term.
 * With salinity 0 only the pure-water term remains (used for fresh and heavy water too).
 */
struct FrancoisGarrison {
    double boricKHz = 0.0, boricA = 0.0;   ///< f1 [kHz], A1 [dB/(km kHz)] (pH dependent)
    double mgso4KHz = 0.0, mgso4A = 0.0;   ///< f2 [kHz], A2 [dB/(km kHz)]
    double waterA = 0.0;                   ///< A3 [dB/(km kHz^2)]
    double dbPerKm(double fKHz) const;
};
FrancoisGarrison francoisGarrison(double temperatureC, double salinityPsu, double pH, double soundSpeed);

} // namespace liquid
} // namespace space
