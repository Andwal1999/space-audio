#pragma once
#include "space/core/Bands.h"
#include "space/core/Vec3.h"
#include <array>
#include <algorithm>
#include <complex>
#include <string>
#include <vector>

namespace space {

/** Acoustic surface properties per octave band. */
struct SurfaceMaterial {
    std::string name = "custom";
    BandArray absorption = filledBands(0.1);  ///< random-incidence energy absorption coefficient, 0..1
    BandArray scattering = filledBands(0.1);  ///< scattering coefficient (ISO 17497-1 meaning), 0..1

    /**
     * Optional angle dependence, per band: a locally reacting surface with normalised impedance(s)
     * zeta, alpha(u) = min(1, scale * mean_k 4 Re(zeta_k) u / |zeta_k u + 1|^2), u = cos(theta).
     * Evaluated analytically (no table), so the sharp near-grazing maximum of hard walls at
     * u = 1/|zeta| is reproduced. When used, its diffuse-field (Paris) average equals 'absorption'.
     */
    struct AngleModel {
        std::vector<std::complex<double>> zeta;
        double scale = 1.0;
    };
    std::array<AngleModel, kNumBands> angleModel{};
    bool angleDependent = false;

    /** Absorption in band b for a plane wave arriving with cos(theta) = u (0 = grazing, 1 = normal). */
    double absorptionAt(std::size_t b, double u) const {
        if (!angleDependent) return absorption[b];
        const auto& m = angleModel[b];
        if (m.zeta.empty() || u <= 0.0) return m.zeta.empty() ? absorption[b] : 0.0;
        double sum = 0.0;
        for (const auto& z : m.zeta) {
            const double re = z.real() * u, im = z.imag() * u;
            sum += 4.0 * re / ((re + 1.0) * (re + 1.0) + im * im);
        }
        return std::min(1.0, m.scale * sum / static_cast<double>(m.zeta.size()));
    }
};

/**
 * Rectangular room with one corner at the origin and the opposite corner at (Lx, Ly, Lz).
 * Surface index: 0 = x=0, 1 = x=Lx, 2 = y=0, 3 = y=Ly, 4 = z=0 (floor), 5 = z=Lz (ceiling).
 */
struct ShoeboxRoom {
    Vec3 size{6.0, 4.0, 3.0};
    std::array<SurfaceMaterial, 6> surfaces{};

    double volume() const { return size.x * size.y * size.z; }
    double surfaceArea(int s) const;
    double totalSurfaceArea() const;
    bool contains(const Vec3& p, double margin = 0.0) const;
    /** Area-weighted mean absorption in band b. */
    double meanAbsorption(std::size_t b) const;

    static constexpr std::array<const char*, 6> kSurfaceNames = {"x0", "x1", "y0", "y1", "floor", "ceiling"};
};

} // namespace space
