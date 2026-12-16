#include "space/acoustics/Modes.h"
#include <algorithm>
#include <cmath>

namespace space {

std::vector<RoomMode> shoeboxModes(const ShoeboxRoom& room, double c, double fmax) {
    std::vector<RoomMode> modes;
    if (c <= 0.0) return modes;
    const Vec3 L = room.size;
    const int nxMax = static_cast<int>(2.0 * fmax * L.x / c);
    const int nyMax = static_cast<int>(2.0 * fmax * L.y / c);
    const bool half = room.surfaces[5].reflectionSign < 0.0;
    const int nzMax = static_cast<int>(2.0 * fmax * L.z / c);
    for (int nx = 0; nx <= nxMax; ++nx)
    for (int ny = 0; ny <= nyMax; ++ny)
    for (int nz = 0; nz <= nzMax; ++nz) {
        if (nx == 0 && ny == 0 && nz == 0 && !half) continue;
        const double z = half ? nz + 0.5 : static_cast<double>(nz);
        const double f = 0.5 * c * std::sqrt(std::pow(nx / L.x, 2) + std::pow(ny / L.y, 2) + std::pow(z / L.z, 2));
        if (f > fmax) continue;
        const int nonZero = (nx > 0) + (ny > 0) + (z > 0.0);
        RoomMode m{nx, ny, nz, f, nonZero == 1 ? ModeKind::Axial : (nonZero == 2 ? ModeKind::Tangential : ModeKind::Oblique), half};
        modes.push_back(m);
    }
    std::sort(modes.begin(), modes.end(), [](const RoomMode& a, const RoomMode& b) { return a.frequencyHz < b.frequencyHz; });
    return modes;
}

double schroederFrequency(double t60, double volume) { return 2000.0 * std::sqrt(t60 / volume); }

const char* toString(ModeKind k) {
    switch (k) {
        case ModeKind::Axial: return "axial";
        case ModeKind::Tangential: return "tangential";
        case ModeKind::Oblique: return "oblique";
    }
    return "?";
}

} // namespace space
