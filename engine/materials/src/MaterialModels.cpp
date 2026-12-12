#include "space/materials/MaterialModels.h"
#include "space/core/Constants.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace space::materials::model {

using cd = std::complex<double>;

double absorptionAtAngle(cd zeta, double u) {
    if (u <= 0.0 || !std::isfinite(std::abs(zeta))) return 0.0;
    const cd zc = zeta * u;
    const cd r = (zc - 1.0) / (zc + 1.0);
    return std::clamp(1.0 - std::norm(r), 0.0, 1.0);
}

namespace {
// 48-point Gauss-Legendre nodes/weights on [-1, 1], computed once by Newton iteration.
struct GaussLegendre {
    static constexpr int N = 48;
    std::array<double, N> x{}, w{};
    GaussLegendre() {
        for (int i = 0; i < N; ++i) {
            double z = std::cos(constants::pi * (i + 0.75) / (N + 0.5)), pp = 0.0;
            for (int it = 0; it < 100; ++it) {
                double p1 = 1.0, p2 = 0.0;
                for (int j = 1; j <= N; ++j) { const double p3 = p2; p2 = p1; p1 = ((2.0 * j - 1.0) * z * p2 - (j - 1.0) * p3) / j; }
                pp = N * (z * p1 - p2) / (z * z - 1.0);
                const double z1 = z;
                z = z1 - p1 / pp;
                if (std::abs(z - z1) < 1e-15) break;
            }
            x[i] = z;
            w[i] = 2.0 / ((1.0 - z * z) * pp * pp);
        }
    }
};
const GaussLegendre& gl() { static const GaussLegendre g; return g; }
} // namespace

double parisAverage(const std::function<double(double)>& f) {
    const auto& g = gl();
    double s = 0.0;
    for (int i = 0; i < GaussLegendre::N; ++i) {
        const double u = 0.5 * (g.x[i] + 1.0);
        s += 0.5 * g.w[i] * f(u) * 2.0 * u;
    }
    return s;
}

double diffuseAbsorptionReal(double z) {
    if (z <= 0.0) return 0.0;
    if (z > 1e6) return 8.0 / z; // asymptote, avoids cancellation
    return 8.0 / z * (1.0 + 1.0 / (1.0 + z) - 2.0 / z * std::log1p(z));
}

namespace {
struct Optimum { double z, a; };
const Optimum& optimum() {
    static const Optimum o = [] {
        // Golden-section maximisation on [0.5, 5].
        double a = 0.5, b = 5.0;
        const double g = 0.5 * (std::sqrt(5.0) - 1.0);
        for (int i = 0; i < 200; ++i) {
            const double c = b - g * (b - a), d = a + g * (b - a);
            if (diffuseAbsorptionReal(c) > diffuseAbsorptionReal(d)) b = d; else a = c;
        }
        const double z = 0.5 * (a + b);
        return Optimum{z, diffuseAbsorptionReal(z)};
    }();
    return o;
}
} // namespace

double optimumRealImpedance() { return optimum().z; }
double maximumDiffuseAbsorptionReal() { return optimum().a; }

double realImpedanceForDiffuseAbsorption(double alpha) {
    const auto& o = optimum();
    if (alpha >= o.a) return o.z;
    if (alpha <= 0.0) return std::numeric_limits<double>::infinity();
    // Monotonically decreasing on [z_opt, inf): bisection in log space.
    double lo = std::log(o.z), hi = std::log(1e9);
    for (int i = 0; i < 200; ++i) {
        const double mid = 0.5 * (lo + hi);
        if (diffuseAbsorptionReal(std::exp(mid)) > alpha) lo = mid; else hi = mid;
    }
    return std::exp(0.5 * (lo + hi));
}

PorousProps mikiPorous(double f, double sigma, double rho, double c) {
    constexpr double rhoAirRef = 1.204; // kg/m^3, air at 20 C, 101.325 kPa
    PorousProps p;
    const double X = (rho / rhoAirRef) * f / sigma;
    p.inRange = X >= 0.01 && X <= 1.0;
    const double w = 2.0 * constants::pi * f;
    const double a = std::pow(X, -0.632), b = std::pow(X, -0.618);
    p.zc = rho * c * cd(1.0 + 0.070 * a, -0.107 * a);
    p.kc = (w / c) * cd(1.0 + 0.109 * b, -0.160 * b);
    return p;
}

cd layeredSurfaceImpedance(const std::vector<Layer>& layers, double f, double rho, double c, bool* allInRange) {
    const cd j(0.0, 1.0);
    bool ok = true;
    bool rigid = true; // Z_b = infinity until the first layer
    cd zb(0.0, 0.0);
    // Layers are listed from the room side; the transfer starts at the rigid wall.
    for (auto it = layers.rbegin(); it != layers.rend(); ++it) {
        cd zc, kc;
        if (it->type == Layer::Type::Gas) { zc = rho * c; kc = 2.0 * constants::pi * f / c; }
        else { const auto p = mikiPorous(f, it->flowResistivity, rho, c); zc = p.zc; kc = p.kc; ok &= p.inRange; }
        const double d = std::max(it->thicknessM, 0.0);
        if (d <= 0.0) continue;
        const cd t = std::tan(kc * d);
        if (rigid) { zb = -j * zc / t; rigid = false; }
        else zb = zc * (zb + j * zc * t) / (zc + j * zb * t);
    }
    if (allInRange) *allInRange = ok;
    if (rigid) return cd(std::numeric_limits<double>::infinity(), 0.0);
    return zb;
}

double roughnessScattering(double f, double h, double c, double sMin) {
    const double k = 2.0 * constants::pi * f / c;
    const double a = std::pow(2.0 * k * std::max(h, 0.0), 2.0);
    // Diffuse-field average of the specular factor exp(-a u^2) with weight 2u du: (1 - e^-a) / a.
    const double specular = a < 1e-9 ? 1.0 - 0.5 * a : (1.0 - std::exp(-a)) / a;
    const double s = 1.0 - specular;
    return std::clamp(sMin + (1.0 - sMin) * s, 0.0, 0.99);
}

} // namespace space::materials::model
