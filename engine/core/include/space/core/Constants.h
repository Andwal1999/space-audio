#pragma once

namespace space::constants {

inline constexpr double pi = 3.14159265358979323846;
/** Molar gas constant, J/(mol K), CODATA 2018 (exact). */
inline constexpr double R = 8.314462618;
/** 0 degC in kelvin. */
inline constexpr double kelvinOffset = 273.15;
/** Reference atmospheric pressure, Pa. */
inline constexpr double standardPressurePa = 101325.0;

} // namespace space::constants
