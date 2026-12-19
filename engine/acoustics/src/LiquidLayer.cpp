#include "space/acoustics/LiquidLayer.h"
#include "space/acoustics/Analysis.h"
#include "space/acoustics/LateSynthesis.h"
#include "space/acoustics/Simulator.h"
#include "space/core/Constants.h"
#include "space/core/Random.h"
#include "space/materials/MaterialModels.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <thread>

namespace space::layer {

double pressureReflection(double z1, double c1, double z2, double c2, double u) {
    u = std::clamp(u, 0.0, 1.0);
    const double n = c2 / c1;                       // sin t2 = n sin t1
    const double s2 = n * n * (1.0 - u * u);        // sin^2 t2
    if (s2 >= 1.0) return 1.0;                      // total reflection (|R| = 1; the phase shift is not modelled)
    const double cosT = std::sqrt(1.0 - s2);
    const double den = z2 * u + z1 * cosT;
    return den > 0.0 ? (z2 * u - z1 * cosT) / den : -1.0;
}

double energyTransmission(double z1, double c1, double z2, double c2, double u) {
    if (z2 <= 0.0 || c2 <= 0.0) return 0.0;        // vacuum on the other side: nothing goes through
    const double n = c2 / c1;
    if (n * n * (1.0 - u * u) >= 1.0) return 0.0;  // beyond the critical angle
    const double r = pressureReflection(z1, c1, z2, c2, u);
    return std::clamp(1.0 - r * r, 0.0, 1.0);
}

RefractedPath refractedPath(double hs, double hr, double rho, double cs, double cr) {
    RefractedPath p;
    hs = std::max(hs, 1e-6);
    hr = std::max(hr, 1e-6);
    // Ray parameter q = sin(t) / c is the same on both sides; the horizontal distance grows monotonically with it.
    const double qMax = 1.0 / std::max(cs, cr);
    auto horizontal = [&](double q) {
        const double a = q * cs, b = q * cr;
        return hs * a / std::sqrt(std::max(1e-300, 1.0 - a * a)) + hr * b / std::sqrt(std::max(1e-300, 1.0 - b * b));
    };
    double lo = 0.0, hi = qMax * (1.0 - 1e-15), q = 0.0;
    if (rho > 0.0) {
        for (int i = 0; i < 200; ++i) {
            q = 0.5 * (lo + hi);
            if (horizontal(q) < rho) lo = q; else hi = q;
        }
        q = 0.5 * (lo + hi);
    }
    p.sinS = q * cs;
    p.sinR = q * cr;
    p.cosS = std::sqrt(std::max(0.0, 1.0 - p.sinS * p.sinS));
    p.cosR = std::sqrt(std::max(0.0, 1.0 - p.sinR * p.sinR));
    p.lengthS = hs / std::max(p.cosS, 1e-12);
    p.lengthR = hr / std::max(p.cosR, 1e-12);
    p.timeS = p.lengthS / cs + p.lengthR / cr;
    // Ray-tube spreading: power into the solid angle sin tS dtS dphi arrives on the area rho dphi * dRho cos tR.
    const double dRho = hs / (p.cosS * p.cosS) + hr / (p.cosR * p.cosR) * (cr * p.cosS) / (cs * p.cosR);
    if (rho < 1e-9 * (hs + hr)) {
        const double e = hs + hr * cr / cs;
        p.spreading = 1.0 / (e * e);
    } else {
        p.spreading = p.sinS / (rho * p.cosR * dRho);
    }
    return p;
}

namespace {

enum Side { Liquid = 0, Gas = 1 };

// The surface seen from one side: a fluid half-space (shear 0) of the other medium. From the liquid it is a
// pressure-release boundary (R ~ -1), from the gas an almost rigid one (R ~ +1).
SurfaceMaterial surfaceSeenFrom(const MediumProperties& here, const MediumProperties& other, bool fromLiquid) {
    SurfaceMaterial s;
    s.name = fromLiquid ? "liquid_surface_from_below" : "liquid_surface_from_above";
    s.halfSpace.enabled = true;
    s.angleDependent = true;
    const bool otherPropagates = other.propagates && other.speedOfSound.value > 0.0;
    s.halfSpace.densityRatio = otherPropagates ? other.density.value / here.density.value : 0.0;
    s.halfSpace.longitudinalRatio = otherPropagates ? other.speedOfSound.value / here.speedOfSound.value : 0.0;
    s.halfSpace.shearRatio = 0.0;
    s.reflectionSign = fromLiquid ? -1.0 : 1.0;
    s.scattering = filledBands(0.05); // calm surface: edge diffraction only (as the free surface of a liquid room)
    const double a = materials::model::parisAverage([&](double u) { return SurfaceMaterial::halfSpaceAbsorption(s.halfSpace, u); });
    s.absorption = filledBands(a);
    return s;
}

// ---------------------------------------------------------------- same side: one fluid, one box
SimulationResult sameSide(const SceneDesc& in, const MediumState& liqState, const MediumProperties& liq,
                          const MediumProperties& gas, bool liquidSide) {
    const double h = in.liquidLayer.depthM;
    SceneDesc sub = in;
    sub.liquidLayer.enabled = false;
    if (liquidSide) {
        sub.medium = liqState;
        sub.room.size.z = h;
        sub.materials[5].reset();
        sub.fixedSurfaces[5] = surfaceSeenFrom(liq, gas, true);
    } else {
        sub.room.size.z = in.room.size.z - h;
        sub.source.position.z -= h;
        for (auto& r : sub.receivers) r.position.z -= h;
        sub.materials[4].reset();
        sub.fixedSurfaces[4] = surfaceSeenFrom(gas, liq, false);
    }
    auto res = space::simulate(sub);
    if (!liquidSide)
        for (auto& rr : res.receivers)
            for (auto& a : rr.arrivals) {
                a.imagePosition.z += h;
                for (auto& q : a.reflectionPoints) q.z += h;
            }
    res.room.size = in.room.size;
    res.warnings.push_back(liquidSide
        ? "Liquid layer: source and listener are under the surface. The surface reflects almost everything with inverted phase (pressure release); nothing from the gas above is heard."
        : "Liquid layer: source and listener are above the surface. The liquid surface is an almost rigid floor (only ~0.1 % of the energy enters the liquid at normal incidence, none beyond the critical angle).");
    return res;
}

// ---------------------------------------------------------------- across the surface
struct Zone {
    const MediumProperties* m = nullptr;
    ShoeboxRoom room;        // walls 0-3 and its own floor (liquid) or ceiling (gas), resolved for this medium
    double z0 = 0, z1 = 0;   // vertical extent
    double c = 0, Z = 0;
    BandArray atten{};
};

struct Ray {
    Vec3 pos, dir;
    BandArray e{};
    double t = 0.0;
    int side = 0, gen = 0, zRefl = 0, xyOrder = 0;
    bool specularOnly = true;
    double cutoff = 0.0;
};

Vec3 uniformSphere(Random& rng) {
    const double z = 2.0 * rng.uniform() - 1.0, phi = 2.0 * constants::pi * rng.uniform();
    const double r = std::sqrt(std::max(0.0, 1.0 - z * z));
    return {r * std::cos(phi), r * std::sin(phi), z};
}

Vec3 lambert(Random& rng, int axis, double sgn) {
    const double u1 = rng.uniform(), u2 = rng.uniform();
    const double r = std::sqrt(u1), phi = 2.0 * constants::pi * u2;
    const double a = r * std::cos(phi), b = r * std::sin(phi), n = std::sqrt(std::max(0.0, 1.0 - u1));
    if (axis == 0) return {sgn * n, a, b};
    if (axis == 1) return {a, sgn * n, b};
    return {a, b, sgn * n};
}

struct TraceSetup {
    std::array<Zone, 2> zone;
    double h = 0, Lx = 0, Ly = 0, Lz = 0;
    Vec3 source;
    std::vector<Vec3> receivers;
    int receiverSide = 0, sourceSide = 0;
    double radius = 0.1, maxTime = 1.0, binW = 0.001;
    int excludeOrder = 3, rays = 10000;
    std::uint64_t seed = 1;
    std::vector<std::size_t> bands;
    std::array<std::array<double, 6>, 2> meanScatter{};
    const SimulationSettings* sim = nullptr;
};

// Probability of sending a transmitted copy of a ray through the surface at a hit (its weight is T / q).
constexpr double kSpawnProbability = 0.1;

void traceChunk(const TraceSetup& S, int first, int last, std::uint64_t salt, std::vector<std::vector<BandArray>>& hist) {
    Random rng(S.seed * 0x9E3779B97F4A7C15ull + salt * 0x632BE59BD9B4E019ull + static_cast<std::uint64_t>(first) + 1);
    const std::size_t numBins = hist.empty() ? 0 : hist.front().size();
    const double e0 = 4.0 * constants::pi / S.rays;
    const double receiverVolume = 4.0 / 3.0 * constants::pi * S.radius * S.radius * S.radius;
    std::vector<Ray> stack;
    for (int ray = first; ray < last; ++ray) {
        Ray r0;
        r0.pos = S.source;
        r0.dir = uniformSphere(rng);
        r0.e = filledBands(e0);
        r0.side = S.sourceSide;
        r0.cutoff = e0 * 1e-8;
        stack.push_back(r0);
        while (!stack.empty()) {
            Ray r = stack.back();
            stack.pop_back();
            const Zone& Zn = S.zone[static_cast<std::size_t>(r.side)];
            const Zone& Zo = S.zone[static_cast<std::size_t>(1 - r.side)];
            while (r.t < S.maxTime) {
                // Nearest boundary of this side's box: walls x/y, the side's own floor/ceiling, or the surface.
                double tHit = 1e300; int wall = -1;
                const double lo[3] = {0.0, 0.0, Zn.z0}, hi[3] = {S.Lx, S.Ly, Zn.z1};
                for (int a = 0; a < 3; ++a) {
                    const double d = r.dir[a];
                    if (d > 1e-15) { const double t = (hi[a] - r.pos[a]) / d; if (t < tHit) { tHit = t; wall = 2 * a + 1; } }
                    else if (d < -1e-15) { const double t = (lo[a] - r.pos[a]) / d; if (t < tHit) { tHit = t; wall = 2 * a; } }
                }
                if (wall < 0) break;
                tHit = std::max(tHit, 0.0);
                const bool surfaceHit = (wall == 5 && r.side == Liquid) || (wall == 4 && r.side == Gas);

                if (r.side == S.receiverSide && !(r.specularOnly && r.zRefl == 0 && r.xyOrder <= S.excludeOrder)) {
                    for (std::size_t k = 0; k < S.receivers.size(); ++k) {
                        const Vec3 rel = S.receivers[k] - r.pos;
                        const double tc = rel.dot(r.dir);
                        if (tc < 0.0 || tc > tHit) continue;
                        const double d2 = rel.dot(rel) - tc * tc, r2 = S.radius * S.radius;
                        if (d2 >= r2) continue;
                        const double t = r.t + tc / Zn.c;
                        const auto bin = static_cast<std::size_t>(t / S.binW);
                        if (bin >= numBins) continue;
                        const double w = 2.0 * std::sqrt(r2 - d2) / receiverVolume;
                        for (std::size_t b : S.bands) hist[k][bin][b] += r.e[b] * std::exp(-Zn.atten[b] * tc) * w;
                    }
                }

                r.pos = r.pos + r.dir * tHit;
                r.t += tHit / Zn.c;
                for (std::size_t b : S.bands) r.e[b] *= std::exp(-Zn.atten[b] * tHit);
                const int axis = wall / 2;
                const double u = std::abs(r.dir[axis]);
                double emax = 0.0;
                if (surfaceHit) {
                    // The surface: the ray reflects with 1 - T; now and then a copy carries the transmitted part
                    // (weight T / q, unbiased) into the other medium. Copies do not spawn again (T^2 < -55 dB).
                    const double T = energyTransmission(Zn.Z, Zn.c, Zo.Z, Zo.c, u);
                    if (T > 0.0 && r.gen == 0 && rng.uniform() < kSpawnProbability) {
                        Ray c = r;
                        const double n = Zo.c / Zn.c;
                        const double sinT2 = n * n * (1.0 - u * u);
                        c.dir = Vec3{r.dir.x * n, r.dir.y * n, (r.dir.z > 0 ? 1.0 : -1.0) * std::sqrt(std::max(0.0, 1.0 - sinT2))}.normalized();
                        c.side = 1 - r.side;
                        c.gen = 1;
                        double cmax = 0.0;
                        for (std::size_t b : S.bands) { c.e[b] = r.e[b] * T / kSpawnProbability; cmax = std::max(cmax, c.e[b]); }
                        c.cutoff = cmax * 1e-8;
                        c.pos.z = S.h + (c.dir.z > 0 ? 1e-9 : -1e-9);
                        stack.push_back(c);
                    }
                    for (std::size_t b : S.bands) { r.e[b] *= 1.0 - T; emax = std::max(emax, r.e[b]); }
                    r.dir.at(2) = -r.dir[2];
                    ++r.zRefl;
                } else {
                    const auto& surf = Zn.room.surfaces[wall];
                    for (std::size_t b : S.bands) { r.e[b] *= 1.0 - surf.absorptionAt(b, u); emax = std::max(emax, r.e[b]); }
                    const double inward = (wall % 2 == 0) ? 1.0 : -1.0;
                    const double sm = S.meanScatter[static_cast<std::size_t>(r.side)][static_cast<std::size_t>(wall)];
                    if (rng.uniform() < sm) {
                        for (std::size_t b : S.bands) r.e[b] *= surf.scattering[b] / sm;
                        r.dir = lambert(rng, axis, inward);
                        r.specularOnly = false;
                    } else {
                        if (sm > 0.0)
                            for (std::size_t b : S.bands) r.e[b] *= (1.0 - surf.scattering[b]) / (1.0 - sm);
                        r.dir.at(axis) = -r.dir[axis];
                    }
                    if (axis == 2) ++r.zRefl; else ++r.xyOrder;
                }
                if (emax < r.cutoff) break;
                const double loA[3] = {0.0, 0.0, Zn.z0}, hiA[3] = {S.Lx, S.Ly, Zn.z1};
                r.pos.at(axis) = std::clamp(r.pos[axis], loA[axis] + 1e-9, hiA[axis] - 1e-9);
            }
        }
    }
}

std::vector<EnergyHistogram> traceAcross(TraceSetup S, double maxTime) {
    S.maxTime = maxTime;
    const auto numBins = static_cast<std::size_t>(std::ceil(maxTime / S.binW));
    std::vector<EnergyHistogram> out(S.receivers.size());
    for (auto& h : out) { h.binWidthS = S.binW; h.bins.assign(numBins, BandArray{}); }
    // Bands traced together when their scattering is similar on every wall of both sides (as RayTracer.cpp).
    std::vector<std::vector<std::size_t>> groups;
    for (std::size_t b = 0; b < kNumBands; ++b) {
        bool placed = false;
        if (!groups.empty()) {
            const std::size_t ref = groups.back().front();
            bool close = true;
            for (const auto& z : S.zone)
                for (int k = 0; k < 6; ++k) close &= std::abs(z.room.surfaces[k].scattering[b] - z.room.surfaces[k].scattering[ref]) <= 0.1;
            if (close) { groups.back().push_back(b); placed = true; }
        }
        if (!placed) groups.push_back({b});
    }
    constexpr int kChunk = 1024;
    const int numChunks = (S.rays + kChunk - 1) / kChunk;
    int threads = S.sim->threads > 0 ? S.sim->threads : static_cast<int>(std::thread::hardware_concurrency());
    threads = std::clamp(threads, 1, 64);
    for (std::size_t g = 0; g < groups.size(); ++g) {
        S.bands = groups[g];
        for (int side = 0; side < 2; ++side)
            for (int k = 0; k < 6; ++k) {
                double sum = 0.0;
                bool anyPos = false, anyBelowOne = false;
                for (std::size_t b : S.bands) {
                    const double s = S.zone[static_cast<std::size_t>(side)].room.surfaces[k].scattering[b];
                    sum += s; anyPos |= s > 0.0; anyBelowOne |= s < 1.0;
                }
                double m = sum / static_cast<double>(S.bands.size());
                if (anyPos && m <= 0.0) m = 1e-3;
                if (anyBelowOne && m >= 1.0) m = 1.0 - 1e-3;
                S.meanScatter[static_cast<std::size_t>(side)][static_cast<std::size_t>(k)] = m;
            }
        std::vector<std::vector<std::vector<BandArray>>> parts(static_cast<std::size_t>(numChunks));
        std::atomic<int> next{0};
        auto work = [&] {
            for (int i = next++; i < numChunks && !S.sim->cancelled(); i = next++) {
                auto& part = parts[static_cast<std::size_t>(i)];
                part.assign(S.receivers.size(), std::vector<BandArray>(numBins, BandArray{}));
                traceChunk(S, i * kChunk, std::min(S.rays, (i + 1) * kChunk), g, part);
            }
        };
        std::vector<std::thread> pool;
        for (int t = 1; t < threads; ++t) pool.emplace_back(work);
        work();
        for (auto& t : pool) t.join();
        if (S.sim->cancelled()) return out;
        for (const auto& part : parts)
            for (std::size_t r = 0; r < part.size(); ++r)
                for (std::size_t i = 0; i < numBins; ++i)
                    for (std::size_t b : S.bands) out[r].bins[i][b] += part[r][i][b];
    }
    return out;
}

SimulationResult across(const SceneDesc& in, const MediumState& liqState, const MediumProperties& liq, const MediumProperties& gas,
                        bool sourceInLiquid, std::chrono::steady_clock::time_point t0) {
    SimulationResult res;
    const double h = in.liquidLayer.depthM, Lz = in.room.size.z, fs = in.sampleRate;
    const auto& sim = in.simulation;
    res.medium = sourceInLiquid ? gas : liq; // the listener's medium
    res.warnings = liq.notes;
    for (const auto& n : gas.notes) res.warnings.push_back(n);

    // Each side's room: walls resolved for its own medium; its own floor (liquid) or ceiling (gas); the surface.
    auto sideRoom = [&](bool liquidSide) {
        SceneDesc s = in;
        s.liquidLayer.enabled = false;
        s.medium = liquidSide ? liqState : in.medium;
        const auto& m = liquidSide ? liq : gas;
        ShoeboxRoom room = resolveRoom(s, m, &res.warnings);
        room.size.z = liquidSide ? h : Lz - h;
        room.surfaces[liquidSide ? 5 : 4] = surfaceSeenFrom(m, liquidSide ? gas : liq, liquidSide);
        return room;
    };
    TraceSetup S;
    S.sim = &sim;
    S.h = h; S.Lx = in.room.size.x; S.Ly = in.room.size.y; S.Lz = Lz;
    for (int side = 0; side < 2; ++side) {
        auto& z = S.zone[static_cast<std::size_t>(side)];
        z.m = side == Liquid ? &liq : &gas;
        z.room = sideRoom(side == Liquid);
        z.z0 = side == Liquid ? 0.0 : h;
        z.z1 = side == Liquid ? h : Lz;
        z.c = z.m->speedOfSound.value;
        z.Z = z.m->characteristicImpedance.value;
        for (std::size_t b = 0; b < kNumBands; ++b) z.atten[b] = z.m->energyAttenuationPerM(b);
    }
    S.sourceSide = sourceInLiquid ? Liquid : Gas;
    S.receiverSide = sourceInLiquid ? Gas : Liquid;
    const Zone& ZS = S.zone[static_cast<std::size_t>(S.sourceSide)];
    const Zone& ZR = S.zone[static_cast<std::size_t>(S.receiverSide)];
    res.room = ZR.room;
    res.room.size = in.room.size;
    res.volume = ZR.room.volume();
    res.surfaceArea = ZR.room.totalSurfaceArea();
    res.warnings.push_back(sourceInLiquid
        ? "Liquid layer: the source is in the liquid and the listener above it. Only sound within the narrow cone of the critical angle leaves the liquid, and its pressure falls to a very small fraction (about -65 dB for water and air at normal incidence)."
        : "Liquid layer: the source is above the liquid and the listener in it. Only sound arriving within the critical angle (13 degrees for air and water) enters the liquid; its pressure nearly doubles at the surface but it carries only ~0.1 % of the energy.");
    res.warnings.push_back("Liquid layer: across the surface the wave model (room modes) is not used; all bands come from the geometric model.");
    if (in.creative.enabled) res.warnings.push_back("CREATIVE mode values are not applied across a liquid surface.");

    // Both sides must propagate sound for anything to cross the surface.
    if (!liq.propagates || !gas.propagates) {
        res.silent = true;
        res.lengthS = 0.1;
        const auto n = static_cast<std::size_t>(res.lengthS * fs);
        for (const auto& r : in.receivers) {
            ReceiverResult rr; rr.name = r.name;
            rr.early.assign(n, 0.0); rr.late.assign(n, 0.0); rr.ir.assign(n, 0.0);
            res.receivers.push_back(std::move(rr));
        }
        return res;
    }

    // Listeners on the other side (a spaced pair at one height is always on one side).
    S.source = in.source.position;
    for (const auto& r : in.receivers) {
        Vec3 p = r.position;
        if ((p.z < h) != (S.receiverSide == Liquid)) p.z = S.receiverSide == Liquid ? 0.5 * h : 0.5 * (h + Lz);
        S.receivers.push_back(p);
    }

    // ---- Early part: refracted image paths (mirror images in the four walls; no floor/ceiling images).
    const int N = sim.imageSourceOrder;
    const double hs = std::abs(S.source.z - h);
    auto refl = [](const ShoeboxRoom& room, int k, std::size_t b, double u) {
        const auto& s = room.surfaces[k];
        return std::sqrt(std::max(0.0, (1.0 - s.absorptionAt(b, u)) * (1.0 - s.scattering[b])));
    };
    std::vector<std::vector<Arrival>> arrivals(S.receivers.size());
    for (std::size_t i = 0; i < S.receivers.size(); ++i) {
        const Vec3 rcv = S.receivers[i];
        const double hr = std::abs(rcv.z - h);
        for (int nx = -N; nx <= N; ++nx)
        for (int ny = -N; ny <= N; ++ny)
        for (int u = 0; u <= 1; ++u)
        for (int v = 0; v <= 1; ++v) {
            const int hx0 = std::abs(nx - u), hx1 = std::abs(nx), hy0 = std::abs(ny - v), hy1 = std::abs(ny);
            const int order = hx0 + hx1 + hy0 + hy1;
            if (order > N) continue;
            const Vec3 img{(1 - 2 * u) * S.source.x + 2 * nx * S.Lx, (1 - 2 * v) * S.source.y + 2 * ny * S.Ly, S.source.z};
            const double dx = img.x - rcv.x, dy = img.y - rcv.y, rho = std::hypot(dx, dy);
            const auto path = refractedPath(hs, hr, rho, ZS.c, ZR.c);
            const double T = energyTransmission(ZS.Z, ZS.c, ZR.Z, ZR.c, path.cosS);
            if (T <= 0.0) continue;
            // Wall reflections are evaluated on the side where most of the horizontal travel happens.
            const double fS = rho > 0.0 ? hs * path.sinS / std::max(path.cosS, 1e-12) / rho : 0.5;
            const bool onSource = fS >= 0.5;
            const ShoeboxRoom& wr = onSource ? ZS.room : ZR.room;
            const double sinW = onSource ? path.sinS : path.sinR;
            const double ux = rho > 0.0 ? sinW * std::abs(dx) / rho : 0.0, uy = rho > 0.0 ? sinW * std::abs(dy) / rho : 0.0;
            Arrival a;
            a.order = order;
            a.timeS = path.timeS;
            a.distanceM = path.lengthS + path.lengthR;
            a.imagePosition = img;
            const double base = std::sqrt(T * ZR.Z / ZS.Z * std::min(path.spreading, 100.0)); // near field limited at 0.1 m
            for (std::size_t b = 0; b < kNumBands; ++b) {
                double g = base * ZS.m->amplitudeFactor(b, path.lengthS) * ZR.m->amplitudeFactor(b, path.lengthR);
                if (hx0) g *= std::pow(refl(wr, 0, b, ux), hx0);
                if (hx1) g *= std::pow(refl(wr, 1, b, ux), hx1);
                if (hy0) g *= std::pow(refl(wr, 2, b, uy), hy0);
                if (hy1) g *= std::pow(refl(wr, 3, b, uy), hy1);
                a.amplitude[b] = g;
            }
            arrivals[i].push_back(a);
        }
        std::sort(arrivals[i].begin(), arrivals[i].end(), [](const Arrival& a, const Arrival& b) { return a.timeS < b.timeS; });
    }

    // ---- Late part: rays from the source; copies cross the surface; the listener's side is recorded.
    S.binW = sim.histogramBinS;
    S.excludeOrder = N;
    S.rays = std::max(1000, sim.rayCount);
    S.seed = sim.seed;
    double radius = sim.receiverRadiusM;
    if (radius <= 0.0) {
        radius = std::min(automaticReceiverRadius(ZR.room.volume(), S.rays), 1.0);
        for (const auto& p : S.receivers) {
            const double d = std::min({p.x, p.y, S.Lx - p.x, S.Ly - p.y, p.z - ZR.z0, ZR.z1 - p.z});
            radius = std::min(radius, 0.9 * d);
        }
        radius = std::max(radius, 0.05);
    }
    S.radius = radius;
    const auto ts = std::chrono::steady_clock::now();
    double tmax = 0.0;
    for (const auto& z : S.zone)
        for (std::size_t b = 0; b < kNumBands; ++b)
            tmax = std::max({tmax, eyringT60(z.room, *z.m, b), axialDecayBoundT60(z.room, *z.m, b)});
    double traceLength = sim.maxTimeS > 0.0 ? sim.maxTimeS : std::clamp(1.2 * tmax + 0.1, kMinIrLengthS, kMaxIrLengthS);
    const double ratio = ZR.Z / ZS.Z; // intensity -> pressure^2 in the listener's medium, re the source's
    auto trace = [&](double len) {
        auto hs2 = traceAcross(S, len);
        if (sim.cancelled()) throw SimulationCancelled();
        for (auto& hh : hs2) for (auto& bin : hh.bins) for (auto& v : bin) v *= ratio;
        return hs2;
    };
    auto histograms = trace(traceLength);
    if (sim.maxTimeS <= 0.0)
        for (int pass = 0; pass < 2 && traceLength < kMaxIrLengthS; ++pass) {
            bool reached = true;
            for (const auto& hh : histograms) reached = reached && decayTimeToLevel(hh, -60.0) >= 0.0;
            if (reached) break;
            double t60 = 0.0;
            for (const auto& hh : histograms) t60 = std::max(t60, tailDecayT60(hh));
            traceLength = std::clamp(t60 > 0.0 ? 1.2 * t60 + 0.1 : 2.0 * traceLength, 1.5 * traceLength, kMaxIrLengthS);
            histograms = trace(traceLength);
        }
    res.stageTimes.trace = std::chrono::duration<double>(std::chrono::steady_clock::now() - ts).count();
    double length = traceLength;
    if (sim.maxTimeS <= 0.0) {
        double t60 = 0.0;
        bool reached = true;
        for (const auto& hh : histograms) {
            const double t = decayTimeToLevel(hh, -60.0);
            if (t < 0.0) reached = false; else t60 = std::max(t60, t);
        }
        if (reached) length = std::clamp(1.1 * t60 + 0.05, kMinIrLengthS, traceLength);
        else if (traceLength >= kMaxIrLengthS) res.warnings.push_back("The decay is longer than the 15 s impulse-response limit; the tail is cut at 15 s.");
    }
    const auto n = static_cast<std::size_t>(std::ceil(length * fs));
    res.lengthS = static_cast<double>(n) / fs;

    res.receivers.resize(S.receivers.size());
    for (std::size_t i = 0; i < S.receivers.size(); ++i) {
        auto& rr = res.receivers[i];
        rr.name = in.receivers[i].name;
        rr.arrivals = arrivals[i];
        rr.histogram = histograms[i];
        double last = 0.0;
        for (const auto& a : rr.arrivals) last = std::max(last, a.timeS);
        rr.early = renderArrivals(rr.arrivals, fs, std::min(n, static_cast<std::size_t>(std::ceil((last + 0.5) * fs))));
        rr.late = synthesizeLate(rr.histogram, fs, n, ZR.room.volume(), ZR.c, sim.seed * 7919u + i, 20000.0);
        rr.early.resize(n, 0.0);
        // Nothing arrives before the fastest path through the surface (Fermat: the refracted direct path).
        const double rho = std::hypot(S.source.x - S.receivers[i].x, S.source.y - S.receivers[i].y);
        const double tFirst = refractedPath(hs, std::abs(S.receivers[i].z - h), rho, ZS.c, ZR.c).timeS;
        applyCausalWindow(rr.early, std::floor(tFirst * fs));
        applyCausalWindow(rr.late, std::floor(tFirst * fs));
        rr.ir.resize(n);
        for (std::size_t k = 0; k < n; ++k) rr.ir[k] = rr.early[k] + rr.late[k];
    }
    if (res.lengthS >= kMaxIrLengthS - 1e-6) {
        const auto fade = std::min<std::size_t>(static_cast<std::size_t>(fs), n);
        for (auto& rr : res.receivers)
            for (auto* v : {&rr.early, &rr.late, &rr.ir})
                for (std::size_t i = 0; i < fade; ++i) (*v)[n - 1 - i] *= 0.5 - 0.5 * std::cos(constants::pi * static_cast<double>(i) / static_cast<double>(fade));
    }
    res.elapsedS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return res;
}

} // namespace

SimulationResult simulate(const SceneDesc& in) {
    const auto t0 = std::chrono::steady_clock::now();
    const double h = in.liquidLayer.depthM;
    MediumState liqState = in.liquidLayer.liquid;
    liqState.type = MediumType::Liquid;
    liqState.pressurePa = in.medium.pressurePa;
    liqState.freeSurface = false;
    const auto liq = computeMedium(liqState);
    const auto gas = computeMedium(in.medium);
    if (in.receivers.empty()) throw std::runtime_error("no receivers");
    const bool srcLiquid = in.source.position.z < h;
    const bool rcvLiquid = in.receivers.front().position.z < h;
    SimulationResult res = srcLiquid == rcvLiquid ? sameSide(in, liqState, liq, gas, srcLiquid)
                                                  : across(in, liqState, liq, gas, srcLiquid, t0);
    res.elapsedS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return res;
}

} // namespace space::layer
