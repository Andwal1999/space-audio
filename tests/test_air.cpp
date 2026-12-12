#include "space/physics/Air.h"
#include "space/physics/Medium.h"
#include "catch_amalgamated.hpp"
#include <cmath>

using namespace space;
using Catch::Approx;

TEST_CASE("Speed of sound in air follows the ideal-gas model") {
    // Dry air at 20 C: 343.2 m/s; at 0 C: 331.3 m/s (standard reference values).
    REQUIRE(air::speedOfSound(293.15, 101325.0, 0.0) == Approx(343.2).margin(0.3));
    REQUIRE(air::speedOfSound(273.15, 101325.0, 0.0) == Approx(331.3).margin(0.3));
    // Humidity raises c slightly (about +0.3 % at 20 C, 50 % RH... well below 1 %).
    const double humid = air::speedOfSound(293.15, 101325.0, 50.0);
    REQUIRE(humid > air::speedOfSound(293.15, 101325.0, 0.0));
    REQUIRE(humid < 343.2 * 1.01);
    // Ideal gas: c does not depend on pressure for dry air.
    REQUIRE(air::speedOfSound(293.15, 80000.0, 0.0) == Approx(air::speedOfSound(293.15, 101325.0, 0.0)).epsilon(1e-12));
}

TEST_CASE("Air absorption matches ISO 9613 reference values") {
    // Reference: ISO 9613-2 Table 2 (dB/km, 101.325 kPa), evaluated at exact base-10 octave
    // mid-frequencies 1000 * 10^(0.3 k) which the standard tables use.
    struct Row { double tC, rh, f, dbPerKm; };
    const Row rows[] = {
        {20, 70, 1000.0, 5.0}, {20, 70, 1995.26, 9.0}, {20, 70, 3981.07, 22.9},
        {15, 50, 1000.0, 4.2}, {15, 50, 1995.26, 10.8}, {15, 50, 3981.07, 36.2},
        {10, 70, 1000.0, 3.7}, {10, 70, 3981.07, 32.8},
    };
    for (const auto& r : rows) {
        const double v = air::iso9613AttenuationDbPerM(r.f, r.tC + 273.15, 101325.0, r.rh) * 1000.0;
        INFO("T=" << r.tC << " RH=" << r.rh << " f=" << r.f << " got " << v << " dB/km");
        REQUIRE(v == Approx(r.dbPerKm).epsilon(0.03).margin(0.1));
    }
}

TEST_CASE("Vacuum is an exact non-propagating medium") {
    MediumState s;
    s.type = MediumType::Vacuum;
    const auto m = computeMedium(s);
    REQUIRE_FALSE(m.propagates);
    REQUIRE(m.speedOfSound.value == 0.0);
}

TEST_CASE("Out-of-range states are labelled, not hidden") {
    MediumState s;
    s.temperatureC = 80.0;
    const auto m = computeMedium(s);
    REQUIRE(m.propagates);
    REQUIRE(m.attenuationConfidence[4] == Confidence::Estimated);
    REQUIRE_FALSE(m.notes.empty());
}
