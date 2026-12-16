#pragma once
#include "space/core/Bands.h"
#include "space/core/Confidence.h"
#include "space/physics/Gas.h"
#include "space/physics/Liquid.h"
#include <string>
#include <vector>

namespace space {

/**
 * What fills the space.
 *  - Air: standard air; absorption from ISO 9613-1 (the only gas with a published standard).
 *  - Vacuum: exact special case, no acoustic propagation at all.
 *  - Mixture: any pure gas or mixture of gases (composition below), physical model of docs/medium-model.md.
 *  - Liquid: the room is filled with a liquid (MediumState::liquid): water, a liquefied gas or an acid.
 *    Walls then reflect according to the impedance of the wall material against the liquid
 *    (materials::resolve), see docs/medium-model.md, section "Liquids".
 */
enum class MediumType { Air, Vacuum, Mixture, Liquid };

/** One component of a gas mixture, mole (= volume) fraction. Gas::Air may be used as a component. */
struct GasFraction {
    Gas gas = Gas::Air;
    double fraction = 1.0;
};

/** User-facing thermodynamic state of the medium. */
struct MediumState {
    MediumType type = MediumType::Air;
    /** Dry composition for MediumType::Mixture; normalised internally. Ignored for Air and Vacuum. */
    std::vector<GasFraction> composition;
    double temperatureC = 20.0;
    double pressurePa = 101325.0;
    /** Relative humidity of the gas: water vapour is added to every gas (0 % = perfectly dry gas). */
    double relativeHumidityPercent = 50.0;

    /** MediumType::Liquid: which liquid. temperatureC and pressurePa apply to it too (humidity does not). */
    Liquid liquid = Liquid::Water;
    /** Sea water only: practical salinity (PSU, ~g/kg), 0..42, and pH (boric-acid absorption), 7.7..8.3 typical. */
    double salinityPsu = 35.0;
    double pH = 8.0;
    /**
     * Liquids only: the ceiling is the free surface of the liquid (gas above it) instead of the ceiling
     * material: a pressure-release boundary that reflects almost all energy with inverted phase.
     */
    bool freeSurface = false;

    /** Convenience: a single pure gas (Gas::Air gives the ISO air model). */
    static MediumState pure(Gas g);
    /** Convenience: a liquid at its typical temperature (room temperature or normal boiling point), 1 atm. */
    static MediumState ofLiquid(Liquid l);
};

/** A value together with how much it can be trusted. */
struct Quantity {
    double value = 0.0;
    Confidence confidence = Confidence::Computed;
};

/** One molecular relaxation process that absorbs sound (single-relaxation model). */
struct RelaxationProcess {
    std::string name;          ///< e.g. "CO2 vibration", "N2 rotation"
    double frequencyHz = 0.0;  ///< relaxation frequency 1 / (2 pi tau)
    double strength = 0.0;     ///< relaxation strength epsilon = gamma_inf / gamma_0 - 1
    Confidence confidence = Confidence::Estimated;
};

/** A user-visible remark: stable key (for UI translation) plus English text (for reports/logs). */
struct MediumNote {
    std::string key;
    std::string text;
};

/** Everything the acoustic simulation needs to know about the medium. */
struct MediumProperties {
    bool propagates = true;           ///< false in vacuum: no acoustic propagation at all
    bool liquid = false;              ///< MediumType::Liquid (walls reflect by impedance, see materials::resolve)
    Liquid liquidKind = Liquid::Water;
    bool freeSurface = false;         ///< liquid with a free surface at the ceiling (pressure release)
    double temperatureC = 20.0;       ///< temperature actually used (liquids: clamped to the liquid range)
    double pressurePa = 101325.0;     ///< pressure actually used (liquids: at least the vapour pressure)
    Quantity speedOfSound;            ///< m/s (low-frequency, equilibrium value)
    Quantity density;                 ///< kg/m^3
    Quantity characteristicImpedance; ///< rho*c, Pa s/m (rayl)
    Quantity viscosity;               ///< shear viscosity, Pa s
    Quantity thermalConductivity;     ///< W/(m K)
    Quantity specificHeatCp;          ///< isobaric heat capacity, J/(kg K)
    Quantity heatCapacityRatio;       ///< gamma (ideal-gas part)
    Quantity molarMass;               ///< kg/mol
    Quantity compressibility;         ///< Z = p / (rho R T / M)
    std::vector<GasFraction> composition; ///< actual composition including water vapour
    std::vector<RelaxationProcess> relaxations;

    /** Attenuation per band in dB/m (sound pressure level), at band centre frequency. */
    BandArray attenuationDbPerM{};
    std::array<Confidence, kNumBands> attenuationConfidence{};
    std::vector<std::string> notes;   ///< validity remarks (English), same order as noteKeys
    std::vector<std::string> noteKeys;///< stable keys of the remarks, for translated UIs

    /** Energy attenuation coefficient m (1/m) so that E(d) = E0 * exp(-m d). */
    double energyAttenuationPerM(std::size_t band) const { return attenuationDbPerM[band] / 4.342944819032518; }
    /** Pressure-amplitude factor after travelling d metres. */
    double amplitudeFactor(std::size_t band, double distanceM) const;
    /** Attenuation at any frequency, dB/m (same model as the bands). */
    double attenuationDbPerMAt(double frequencyHz) const;

    void addNote(const std::string& key, const std::string& text) { noteKeys.push_back(key); notes.push_back(text); }

    /** CREATIVE mode only: multiplier of attenuationDbPerMAt (the band values are scaled directly). 1 = physical. */
    double attenuationScale = 1.0;

    // Model internals used by attenuationDbPerMAt.
    bool isoAir = false;
    double isoT = 293.15, isoP = 101325.0, isoRh = 50.0;
    double classicalPerHz2 = 0.0; ///< classical (viscous + thermal) amplitude attenuation, Np/m per Hz^2
};

/** Which absorption model to use for air. Auto = ISO 9613-1 for MediumType::Air. */
enum class AbsorptionModel { Auto, Generic };

/** Compute medium properties for the given state. Never throws; problems are reported in notes/confidence. */
MediumProperties computeMedium(const MediumState& state, AbsorptionModel model = AbsorptionModel::Auto);

std::string toString(MediumType t);
bool mediumTypeFromString(const std::string& s, MediumType& out);

/** Saturation pressure of water (ISO 9613-1 Annex B formula), Pa. */
double waterSaturationPressure(double temperatureK);

} // namespace space
