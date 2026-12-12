#include "space/acoustics/RayTracer.h"
#include "space/core/Constants.h"
#include "space/core/Random.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <thread>

namespace space {

double automaticReceiverRadius(double volume, int rayCount) {
    // Enough detections per time bin in the late field while staying small against the room.
    // Based on the common rule r ~ sqrt(V / (pi N)) * k, clamped to sensible limits.
    const double r = 6.0 * std::sqrt(volume / (constants::pi * std::max(rayCount, 1)));
    return std::clamp(r, 0.1, 0.25 * std::cbrt(volume));
}

namespace {

constexpr int kChunk = 2048;

Vec3 uniformSphere(Random& rng) {
    const double z = 2.0 * rng.uniform() - 1.0;
    const double phi = 2.0 * constants::pi * rng.uniform();
    const double r = std::sqrt(std::max(0.0, 1.0 - z * z));
    return {r * std::cos(phi), r * std::sin(phi), z};
}

// Cosine-weighted (Lambert) direction around inward normal axis 'axis' (0,1,2) with sign 'sgn'.
Vec3 lambert(Random& rng, int axis, double sgn) {
    const double u1 = rng.uniform(), u2 = rng.uniform();
    const double r = std::sqrt(u1);
    const double phi = 2.0 * constants::pi * u2;
    const double a = r * std::cos(phi), b = r * std::sin(phi), n = std::sqrt(std::max(0.0, 1.0 - u1));
    Vec3 d;
    if (axis == 0) d = {sgn * n, a, b};
    else if (axis == 1) d = {a, sgn * n, b};
    else d = {a, b, sgn * n};
    return d;
}

struct Context {
    const ShoeboxRoom* room;
    const MediumProperties* medium;
    Vec3 source;
    std::vector<Vec3> receivers;
    double radius, maxTime, binWidth, c;
    int excludeOrder;
    std::size_t numBins;
    std::uint64_t seed;
    int rayCount;
    BandArray energyAtten{};  // m per band (1/m)
    std::array<BandArray, 6> keep{};      // 1 - alpha
    std::array<BandArray, 6> scatter{};   // s
    std::array<double, 6> meanScatter{};
    std::vector<std::size_t> bands;          // bands traced in this pass
    std::uint64_t groupSalt = 0;
};

struct ChunkResult {
    std::vector<std::vector<BandArray>> hist; // [receiver][bin]
    long long reflections = 0, detections = 0;
};

void traceChunk(const Context& ctx, int chunkIndex, ChunkResult& res) {
    Random rng(ctx.seed * 0x9E3779B97F4A7C15ull + ctx.groupSalt * 0x632BE59BD9B4E019ull
               + static_cast<std::uint64_t>(chunkIndex) + 1);
    res.hist.assign(ctx.receivers.size(), std::vector<BandArray>(ctx.numBins, BandArray{}));
    const int first = chunkIndex * kChunk;
    const int last = std::min(ctx.rayCount, first + kChunk);
    const double e0 = 4.0 * constants::pi / ctx.rayCount; // see header: matches 1/d^2 of the direct sound
    const double receiverVolume = 4.0 / 3.0 * constants::pi * ctx.radius * ctx.radius * ctx.radius;
    const double maxPath = ctx.maxTime * ctx.c;
    const Vec3 L = ctx.room->size;

    for (int ray = first; ray < last; ++ray) {
        Vec3 pos = ctx.source;
        Vec3 dir = uniformSphere(rng);
        BandArray e = filledBands(e0);
        double path = 0.0;
        int order = 0;
        bool specularOnly = true;
        const double cutoff = e0 * 1e-8; // -80 dB

        while (path < maxPath) {
            // Distance to the nearest wall along dir.
            double tHit = 1e300; int wall = -1;
            for (int a = 0; a < 3; ++a) {
                const double d = dir[a];
                if (d > 1e-15) { const double t = (L[a] - pos[a]) / d; if (t < tHit) { tHit = t; wall = 2 * a + 1; } }
                else if (d < -1e-15) { const double t = -pos[a] / d; if (t < tHit) { tHit = t; wall = 2 * a; } }
            }
            if (wall < 0) break;
            tHit = std::max(tHit, 0.0);

            // Detection: segment [pos, pos + tHit*dir] against each receiver sphere.
            const bool record = !(specularOnly && order <= ctx.excludeOrder);
            if (record) {
                for (std::size_t r = 0; r < ctx.receivers.size(); ++r) {
                    const Vec3 rel = ctx.receivers[r] - pos;
                    const double tc = rel.dot(dir);
                    if (tc < 0.0 || tc > tHit) continue;
                    const double d2 = rel.dot(rel) - tc * tc;
                    const double r2 = ctx.radius * ctx.radius;
                    if (d2 >= r2) continue;
                    const double chord = 2.0 * std::sqrt(r2 - d2);
                    const double t = (path + tc) / ctx.c;
                    const auto bin = static_cast<std::size_t>(t / ctx.binWidth);
                    if (bin >= ctx.numBins) continue;
                    const double w = chord / receiverVolume;
                    for (std::size_t b : ctx.bands)
                        res.hist[r][bin][b] += e[b] * std::exp(-ctx.energyAtten[b] * tc) * w;
                    ++res.detections;
                }
            }

            // Move to the wall, apply air and wall absorption.
            path += tHit;
            pos = pos + dir * tHit;
            double emax = 0.0;
            const auto& surf = ctx.room->surfaces[wall];
            const bool angular = surf.angleDependent;
            const double u = std::abs(dir[wall / 2]); // cos of the angle of incidence
            for (std::size_t b : ctx.bands) {
                const double keep = angular ? 1.0 - surf.absorptionAt(b, u) : ctx.keep[wall][b];
                e[b] *= std::exp(-ctx.energyAtten[b] * tHit) * keep;
                emax = std::max(emax, e[b]);
            }
            ++order;
            ++res.reflections;
            if (emax < cutoff) break;

            // Reflection: choose diffuse with probability s_mean of this band group, and weight
            // bands so that each receives exactly s_b of its energy as diffuse on average.
            // Groups only hold bands with similar scattering, which keeps these weights close
            // to 1: large weights would make the per-ray energy drift and bias finite samples.
            const int axis = wall / 2;
            const double inward = (wall % 2 == 0) ? 1.0 : -1.0;
            const double sm = ctx.meanScatter[wall];
            if (rng.uniform() < sm) {
                for (std::size_t b : ctx.bands) e[b] *= ctx.scatter[wall][b] / sm;
                dir = lambert(rng, axis, inward);
                specularOnly = false;
            } else {
                if (sm > 0.0)
                    for (std::size_t b : ctx.bands) e[b] *= (1.0 - ctx.scatter[wall][b]) / (1.0 - sm);
                dir.at(axis) = -dir[axis];
            }
            // Keep the point strictly inside to avoid re-hitting the same wall.
            pos.at(axis) = std::clamp(pos[axis], 1e-9, L[axis] - 1e-9);
        }
    }
}

} // namespace

std::vector<EnergyHistogram> traceRays(const SceneDesc& scene, const MediumProperties& medium,
                                       double maxTimeS, double radius, int excludeOrder, RayTraceStats* stats) {
    std::vector<EnergyHistogram> out(scene.receivers.size());
    const double binW = scene.simulation.histogramBinS;
    const auto numBins = static_cast<std::size_t>(std::ceil(maxTimeS / binW)) + 1;
    for (auto& h : out) { h.binWidthS = binW; h.bins.assign(numBins, BandArray{}); }
    if (!medium.propagates || scene.simulation.rayCount <= 0) return out;

    Context ctx;
    ctx.room = &scene.room;
    ctx.medium = &medium;
    ctx.source = scene.source.position;
    for (const auto& r : scene.receivers) ctx.receivers.push_back(r.position);
    ctx.radius = radius;
    ctx.maxTime = maxTimeS;
    ctx.binWidth = binW;
    ctx.c = medium.speedOfSound.value;
    ctx.excludeOrder = excludeOrder;
    ctx.numBins = numBins;
    ctx.seed = scene.simulation.seed;
    ctx.rayCount = scene.simulation.rayCount;
    for (std::size_t b = 0; b < kNumBands; ++b) ctx.energyAtten[b] = medium.energyAttenuationPerM(b);
    for (int k = 0; k < 6; ++k)
        for (std::size_t b = 0; b < kNumBands; ++b) {
            ctx.keep[k][b] = 1.0 - scene.room.surfaces[k].absorption[b];
            ctx.scatter[k][b] = scene.room.surfaces[k].scattering[b];
        }

    // Group bands whose scattering differs by at most kGroupTolerance on every surface.
    // Each group is traced with its own rays, so a band never relies on rays whose
    // direction statistics were chosen for a very different scattering coefficient.
    constexpr double kGroupTolerance = 0.1;
    std::vector<std::vector<std::size_t>> groups;
    for (std::size_t b = 0; b < kNumBands; ++b) {
        bool placed = false;
        if (!groups.empty()) {
            const std::size_t ref = groups.back().front();
            bool close = true;
            for (int k = 0; k < 6; ++k) close &= std::abs(ctx.scatter[k][b] - ctx.scatter[k][ref]) <= kGroupTolerance;
            if (close) { groups.back().push_back(b); placed = true; }
        }
        if (!placed) groups.push_back({b});
    }

    const int numChunks = (ctx.rayCount + kChunk - 1) / kChunk;
    int threads = scene.simulation.threads > 0 ? scene.simulation.threads : static_cast<int>(std::thread::hardware_concurrency());
    threads = std::clamp(threads, 1, 64);
    RayTraceStats st;
    st.receiverRadiusM = radius;

    for (std::size_t g = 0; g < groups.size(); ++g) {
        ctx.bands = groups[g];
        ctx.groupSalt = g;
        for (int k = 0; k < 6; ++k) {
            double sum = 0;
            bool anyPos = false, anyBelowOne = false;
            for (std::size_t b : ctx.bands) {
                sum += ctx.scatter[k][b];
                anyPos |= ctx.scatter[k][b] > 0.0;
                anyBelowOne |= ctx.scatter[k][b] < 1.0;
            }
            ctx.meanScatter[k] = sum / static_cast<double>(ctx.bands.size());
            // A band with s_b > 0 needs a non-zero choice probability; same for s_b < 1.
            if (anyPos && ctx.meanScatter[k] <= 0.0) ctx.meanScatter[k] = 1e-3;
            if (anyBelowOne && ctx.meanScatter[k] >= 1.0) ctx.meanScatter[k] = 1.0 - 1e-3;
        }

        std::vector<ChunkResult> groupResults(numChunks);
        std::atomic<int> next{0};
        auto worker = [&] {
            for (int i = next++; i < numChunks; i = next++) traceChunk(ctx, i, groupResults[i]);
        };
        std::vector<std::thread> pool;
        for (int t = 1; t < threads; ++t) pool.emplace_back(worker);
        worker();
        for (auto& t : pool) t.join();
        // Merge in chunk order: identical result for any thread count.
        for (const auto& cr : groupResults) {
            st.reflections += cr.reflections;
            st.detections += cr.detections;
            for (std::size_t r = 0; r < out.size(); ++r)
                for (std::size_t i = 0; i < numBins; ++i)
                    for (std::size_t b : ctx.bands) out[r].bins[i][b] += cr.hist[r][i][b];
        }
    }

    if (stats) *stats = st;
    return out;
}

} // namespace space
