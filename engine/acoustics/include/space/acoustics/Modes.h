#pragma once
#include "space/physics/ShoeboxRoom.h"
#include <vector>

namespace space {

enum class ModeKind { Axial, Tangential, Oblique };

struct RoomMode {
    int nx = 0, ny = 0, nz = 0;
    double frequencyHz = 0;
    ModeKind kind = ModeKind::Axial;
};

/** Analytic eigenfrequencies of a rigid-walled shoebox room up to maxFrequencyHz, sorted. */
std::vector<RoomMode> shoeboxModes(const ShoeboxRoom& room, double speedOfSound, double maxFrequencyHz);

/** Schroeder frequency 2000 * sqrt(T60 / V) in Hz. */
double schroederFrequency(double t60S, double volume);

const char* toString(ModeKind k);

} // namespace space
