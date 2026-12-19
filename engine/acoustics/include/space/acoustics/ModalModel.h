#pragma once
#include "space/acoustics/Modes.h"
#include "space/core/Crossover.h"
#include "space/physics/Medium.h"
#include "space/physics/ShoeboxRoom.h"
#include <atomic>
#include <vector>

namespace space {

/**
 * Wave-based low-frequency model of a shoebox room: a sum of its eigenmodes (stage 5).
 *
 * Mode shapes and frequencies are the analytic solution for rigid walls,
 *   psi_n(x) = cos(nx pi x / Lx) cos(ny pi y / Ly) cos(nz pi z / Lz),  f_n = c/2 sqrt((nx/Lx)^2 + ...).
 * Wall and medium losses enter as a damping constant per mode (first-order perturbation for walls of small
 * admittance, Morse & Ingard 1968; Kuttruff, Room Acoustics, ch. 3):
 *   delta_n = c / (8 V) * sum_w a_w(f_n) S_w eps_w  +  c m(f_n) / 2,
 * eps_w = 1 when the mode varies along the wall normal and 1/2 when it does not (the wall is then met at
 * grazing incidence), a_w = -ln(1 - alpha_w) with alpha_w the random-incidence absorption of the material
 * resolved for the current medium, m the medium's energy attenuation (1/m). For oblique modes this is the
 * Eyring decay of the room; axial and tangential modes decay more slowly, as in real rooms.
 * Scattering surfaces couple the modes and pull every mode towards the diffuse (Eyring) decay; this is
 * estimated by blending the sum with eps_w = 1 by the area-weighted scattering coefficient s(f_n):
 *   sum = (1 - s) * sum_w a_w S_w eps_w + s * sum_w a_w S_w.
 * Limits (also in docs/adr/0006): frequencies are those of rigid walls (no shift from the wall reactance);
 * the damping is first order in the wall admittance, so for strongly absorbing surfaces (alpha > ~0.3) it is
 * an estimate; no coupling between modes through unevenly distributed absorption.
 */
struct DampedMode {
    RoomMode mode;
    double dampingPerS = 0.0;   ///< delta_n, amplitude decays as exp(-delta t)
    double t60S() const { return dampingPerS > 0.0 ? 6.907755278982137 / dampingPerS : 1e300; }
};

/** Damping constant delta_n (1/s) of one mode. */
double modeDamping(const ShoeboxRoom& room, const MediumProperties& medium, const RoomMode& mode);

/** All modes up to maxFrequencyHz (the (0,0,0) mode excluded) with their damping, sorted by frequency. */
std::vector<DampedMode> dampedShoeboxModes(const ShoeboxRoom& room, const MediumProperties& medium, double maxFrequencyHz);

/** Value of the rigid-wall mode shape at point p (between -1 and 1). */
double modeShape(const ShoeboxRoom& room, const RoomMode& mode, const Vec3& p);

/**
 * Automatic crossover between the wave and the geometric model: twice the Schroeder frequency of the room
 * (using the longest Eyring decay of the 63-250 Hz bands), limited to 60..250 Hz. Above about twice the
 * Schroeder frequency the modes overlap so densely that the geometric model describes the sound field.
 */
double automaticCrossoverHz(const ShoeboxRoom& room, const MediumProperties& medium);

/** Expected number of shoebox modes up to f (Weyl's formula with surface and edge terms). */
double expectedModeCount(const ShoeboxRoom& room, double speedOfSound, double f);

/**
 * Low-passed modal impulse response of a point source at src for each receiver, n samples at fs.
 * Same calibration as the image-source method: free-field direct sound would be a Dirac impulse of weight
 * 1/d. Computed exactly in the frequency domain (every mode's truncated damped sinusoid has a closed-form
 * spectrum), multiplied by xo.low(f) and transformed back: no time aliasing, no sampling aliasing.
 * Modes above the crossover still contribute (their off-resonance response); `modes` should extend well
 * above xo.lowPassEdgeHz() (see chooseMaxModeHz).
 */
std::vector<std::vector<double>> renderModalLowpass(const std::vector<DampedMode>& modes, const ShoeboxRoom& room,
                                                    const MediumProperties& medium, const Vec3& src,
                                                    const std::vector<Vec3>& receivers, double fs, std::size_t n,
                                                    const Crossover& xo, int threads = 0, const std::atomic<bool>* cancel = nullptr);

/**
 * Highest mode frequency to include for a crossover: as high as a fixed computation budget allows,
 * between 3x and 8x the low-pass edge. Including modes far above the crossover keeps the truncation
 * error of the mode sum small near the source (it falls roughly as c / (pi^2 f_max d)).
 */
double chooseMaxModeHz(const ShoeboxRoom& room, double speedOfSound, const Crossover& xo, double fs, std::size_t n,
                       std::size_t receivers);

/** x filtered with xo.high(f), zero phase, same length. */
std::vector<double> highPass(const std::vector<double>& x, double fs, const Crossover& xo);

} // namespace space
