#pragma once
#include "space/core/Bands.h"
#include "space/core/Vec3.h"
#include <array>
#include <algorithm>
#include <cmath>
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

    /**
     * Liquid in the room (MediumType::Liquid): the wall is an elastic half-space (density ratio
     * m = rho_wall / rho_liquid, longitudinal and shear wave speeds relative to the liquid's speed of
     * sound). Plane-wave reflection at a liquid-solid interface (Brekhovskikh & Godin, "Acoustics of
     * Layered Media I", ch. 4):
     *   R = (Z_L cos^2 2t_s + Z_S sin^2 2t_s - Z) / (Z_L cos^2 2t_s + Z_S sin^2 2t_s + Z),
     *   Z = 1/cos t, Z_L = m nL / cos t_L, Z_S = m nS / cos t_S (normalised by rho c of the liquid),
     *   sin t_L = nL sin t, sin t_S = nS sin t (complex cosines beyond the critical angles).
     * alpha(u) = 1 - |R|^2: energy transmitted into the wall (as longitudinal and shear waves) is lost.
     * Beyond both critical angles the reflection is total. nS = 0 gives a fluid (e.g. the gas above
     * a free surface). When enabled it replaces angleModel; 'absorption' holds its Paris average.
     */
    struct HalfSpace {
        bool enabled = false;
        double densityRatio = 1.0;   ///< m
        double longitudinalRatio = 1.0; ///< nL = c_L / c
        double shearRatio = 0.0;     ///< nS = c_S / c (0 = fluid)
    } halfSpace;
    /** Sign of the reflected pressure: -1 for a pressure-release surface (free surface of a liquid). */
    double reflectionSign = 1.0;

    static double halfSpaceAbsorption(const HalfSpace& h, double u) {
        using cd = std::complex<double>;
        if (u <= 0.0) return 0.0;
        u = std::min(u, 1.0);
        const double s2 = 1.0 - u * u; // sin^2 of the angle of incidence
        auto cosOf = [&](double n) { // cos of the refracted angle; branch with Im >= 0 (evanescent)
            const double a = 1.0 - n * n * s2;
            return a >= 0.0 ? cd(std::sqrt(a), 0.0) : cd(0.0, std::sqrt(-a));
        };
        const cd cosL = cosOf(h.longitudinalRatio);
        const cd zL = cd(h.densityRatio * h.longitudinalRatio, 0.0) / (std::abs(cosL) < 1e-12 ? cd(1e-12, 0.0) : cosL);
        cd zWall = zL;
        if (h.shearRatio > 0.0) {
            const cd cosS = cosOf(h.shearRatio);
            const cd zS = cd(h.densityRatio * h.shearRatio, 0.0) / (std::abs(cosS) < 1e-12 ? cd(1e-12, 0.0) : cosS);
            const double sinS2 = h.shearRatio * h.shearRatio * s2; // sin^2 t_S (real)
            const double cos2S = 1.0 - 2.0 * sinS2;                  // cos 2 t_S
            const cd sin2S2 = 4.0 * sinS2 * (cosS * cosS);           // sin^2 2 t_S
            zWall = zL * (cos2S * cos2S) + zS * sin2S2;
        }
        const cd z = cd(1.0 / u, 0.0);
        const cd r = (zWall - z) / (zWall + z);
        return std::clamp(1.0 - std::norm(r), 0.0, 1.0);
    }

    /**
     * CREATIVE mode only (engine/acoustics/Creative.h): alpha -> 1 - (1 - min(1, scale_b alpha))^exponent,
     * applied to angle-dependent values too. 'absorption' already holds the transformed band values.
     * Neutral (scale 1, exponent 1) in PHYSICAL mode.
     */
    BandArray creativeScale = filledBands(1.0);
    double creativeExponent = 1.0;
    bool creativeTransform = false;

    double creativeAlpha(std::size_t b, double alpha) const {
        if (!creativeTransform) return alpha;
        const double a = std::clamp(creativeScale[b] * alpha, 0.0, 1.0);
        return a >= 1.0 ? 1.0 : 1.0 - std::pow(1.0 - a, creativeExponent);
    }

    /** Absorption in band b for a plane wave arriving with cos(theta) = u (0 = grazing, 1 = normal). */
    double absorptionAt(std::size_t b, double u) const {
        if (halfSpace.enabled) return creativeAlpha(b, halfSpaceAbsorption(halfSpace, u));
        if (!angleDependent) return absorption[b];
        const auto& m = angleModel[b];
        if (m.zeta.empty() || u <= 0.0) return m.zeta.empty() ? absorption[b] : 0.0;
        double sum = 0.0;
        for (const auto& z : m.zeta) {
            const double re = z.real() * u, im = z.imag() * u;
            sum += 4.0 * re / ((re + 1.0) * (re + 1.0) + im * im);
        }
        return creativeAlpha(b, std::min(1.0, m.scale * sum / static_cast<double>(m.zeta.size())));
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
