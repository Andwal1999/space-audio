#pragma once

namespace space::air {

/**
 * Atmospheric absorption of pure tones per ISO 9613-1:1993, eq. (3)-(5) and Annex B (saturation pressure).
 * @param frequencyHz  frequency
 * @param temperatureK air temperature
 * @param pressurePa   ambient pressure
 * @param relativeHumidityPercent relative humidity
 * @return attenuation coefficient in dB/m
 */
double iso9613AttenuationDbPerM(double frequencyHz, double temperatureK, double pressurePa, double relativeHumidityPercent);

/** Molar concentration of water vapour h in percent (ISO 9613-1 Annex B). */
double molarConcentrationWaterPercent(double temperatureK, double pressurePa, double relativeHumidityPercent);

/** Speed of sound in humid air, ideal-gas mixture of dry air and water vapour, m/s. */
double speedOfSound(double temperatureK, double pressurePa, double relativeHumidityPercent);

/** Density of humid air (ideal gas), kg/m^3. */
double density(double temperatureK, double pressurePa, double relativeHumidityPercent);

} // namespace space::air
