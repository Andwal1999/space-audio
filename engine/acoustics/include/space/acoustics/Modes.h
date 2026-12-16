#pragma once
#include "space/physics/ShoeboxRoom.h"
#include <vector>

namespace space {

enum class ModeKind { Axial, Tangential, Oblique };

struct RoomMode {
    int nx = 0, ny = 0, nz = 0;
    double frequencyHz = 0;
    ModeKind kind = ModeKind::Axial;
    /**
     * Pressure-release ceiling (free surface of a liquid, z = Lz) over a rigid floor: the z factor is
     * cos((nz + 1/2) pi z / Lz) and nz + 1/2 replaces nz in the frequency (quarter-wave modes).
     */
    bool zHalf = false;
    double zOrder() const { return zHalf ? nz + 0.5 : static_cast<double>(nz); }
};

/**
 * Analytic eigenfrequencies of a rigid-walled shoebox room up to maxFrequencyHz, sorted. When the ceiling
 * is a pressure-release surface (SurfaceMaterial::reflectionSign < 0) the z modes are quarter-wave modes.
 */
std::vector<RoomMode> shoeboxModes(const ShoeboxRoom& room, double speedOfSound, double maxFrequencyHz);

/** Schroeder frequency 2000 * sqrt(T60 / V) in Hz. */
double schroederFrequency(double t60S, double volume);

const char* toString(ModeKind k);

} // namespace space
