#include "space/acoustics/Simulator.h"
#include "space/acoustics/Analysis.h"
#include "space/acoustics/LateSynthesis.h"
#include "space/acoustics/LiquidLayer.h"
#include "space/core/Constants.h"
#include "space/materials/Resolve.h"
#include "space/materials/MaterialModels.h"
#include "space/geometry/RoomShape.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <future>
#include <limits>
#include <stdexcept>

namespace space {

double axialDecayBoundT60(const ShoeboxRoom& room, const MediumProperties& medium, std::size_t b) {
    if (!medium.propagates || medium.speedOfSound.value <= 0.0) return 0.0;
    const double c = medium.speedOfSound.value, m = medium.energyAttenuationPerM(b);
    double worst = 0.0;
    for (int a = 0; a < 3; ++a) {
        const double d = room.size[a];
        // One round trip between the two walls of this axis at normal incidence.
        const double keep = (1.0 - room.surfaces[2 * a].absorptionAt(b, 1.0)) * (1.0 - room.surfaces[2 * a + 1].absorptionAt(b, 1.0));
        const double lossPerTrip = -std::log(std::max(keep, 1e-300)) + m * 2.0 * d; // nepers of energy
        if (lossPerTrip <= 0.0) return std::numeric_limits<double>::infinity();
        worst = std::max(worst, 6.0 * std::log(10.0) * (2.0 * d / c) / lossPerTrip);
    }
    return worst;
}

namespace {
// Samples kept before the direct sound: the main part of the fractional-delay kernel (ImageSource.cpp; its
// Blackman-windowed tails beyond 16 samples are below -70 dB) plus a raised-cosine edge: 0.67 ms at 48 kHz.
constexpr int kCausalGuardSamples = 16;
constexpr int kCausalEdgeSamples = 16;
// Time after the last specular arrival kept for the ringing of the zero-phase band and crossover filters
// (their transitions are 0.2-0.5 octave wide: at 31.5 Hz the ringing is below -150 dB after ~0.3 s).
constexpr double kEarlyRingMarginS = 0.5;

void causalWindowAt(std::vector<double>& v, double first) {
    if (first <= 0.0) return;
    const auto end = static_cast<std::size_t>(std::min(first, static_cast<double>(v.size())));
    const std::size_t edge = std::min<std::size_t>(kCausalEdgeSamples, end);
    for (std::size_t k = 0; k < end - edge; ++k) v[k] = 0.0;
    for (std::size_t j = 0; j < edge; ++j) {
        const double x = (static_cast<double>(j) + 0.5) / static_cast<double>(edge);
        v[end - edge + j] *= 0.5 - 0.5 * std::cos(constants::pi * x);
    }
}

// Decay rate of the end of the histogram: regression of log energy on time over the last 40 % (groups of
// 5 %). Returns the slope (1/s, energy, < 0) and the fitted log power at the end, or slope 0 if unknown.
std::pair<double, double> tailFit(const EnergyHistogram& h, std::size_t band) {
    const std::size_t n = h.bins.size();
    if (n == 0) return {0.0, 0.0};
    const std::size_t group = std::max<std::size_t>(1, n / 20);
    std::vector<std::pair<double, double>> pts; // (group centre time, ln(energy per second))
    for (std::size_t g0 = n - std::min(n, 8 * group); g0 + group <= n; g0 += group) {
        double e = 0.0;
        for (std::size_t i = g0; i < g0 + group; ++i) e += h.bins[i][band];
        if (e > 0.0) pts.push_back({(static_cast<double>(g0) + 0.5 * static_cast<double>(group)) * h.binWidthS,
                                    std::log(e / (static_cast<double>(group) * h.binWidthS))});
    }
    if (pts.size() < 3) return {0.0, 0.0};
    double st = 0, sy = 0, stt = 0, sty = 0;
    for (const auto& [t, y] : pts) { st += t; sy += y; stt += t * t; sty += t * y; }
    const double m = static_cast<double>(pts.size());
    const double den = m * stt - st * st;
    if (den <= 0.0) return {0.0, 0.0};
    const double slope = (m * sty - st * sy) / den; // 1/s, energy
    if (!(slope < 0.0)) return {0.0, 0.0}; // no measurable decay (noise of few detections): unknown
    const double tEnd = static_cast<double>(n) * h.binWidthS;
    return {slope, (sy - slope * st) / m + slope * tEnd};
}
} // namespace

void applyCausalWindow(std::vector<double>& v, double firstArrivalSample) {
    causalWindowAt(v, firstArrivalSample - static_cast<double>(kCausalGuardSamples));
}

double energyBeyondEnd(const EnergyHistogram& h, std::size_t band) {
    // The energy still to come after the end is the integral of the fitted exponential.
    const auto [slope, logPowerAtEnd] = tailFit(h, band);
    if (!(slope < 0.0)) return 0.0;
    return std::exp(logPowerAtEnd) / -slope;
}

double tailDecayT60(const EnergyHistogram& h) {
    double worst = 0.0;
    for (std::size_t b = 0; b < kNumBands; ++b) {
        const double slope = tailFit(h, b).first;
        if (slope < 0.0) worst = std::max(worst, 6.0 * std::log(10.0) / -slope);
    }
    return worst;
}

double decayTimeToLevel(const EnergyHistogram& h, double levelDb) {
    if (h.bins.empty()) return 0.0;
    double worst = 0.0;
    for (std::size_t b = 0; b < kNumBands; ++b) {
        double inside = 0.0;
        for (const auto& bin : h.bins) inside += bin[b];
        if (inside <= 0.0) continue;
        // The histogram may end before the decay does (it is traced for a limited time): the
        // energy after its end belongs to the total too. Without it, the Schroeder curve of a cut
        // histogram always "reaches" any level just before the cut.
        const double beyond = energyBeyondEnd(h, b);
        const double bandTotal = inside + beyond;
        // Schroeder integration: the first bin whose remaining energy is below the level.
        const double threshold = bandTotal * std::pow(10.0, levelDb / 10.0);
        if (beyond > threshold) return -1.0; // not reached within the histogram
        double remaining = bandTotal;
        std::size_t i = 0;
        for (; i < h.bins.size(); ++i) {
            if (remaining <= threshold) break;
            remaining -= h.bins[i][b];
        }
        if (remaining > threshold) return -1.0;
        worst = std::max(worst, static_cast<double>(i) * h.binWidthS);
    }
    return worst;
}

ShoeboxRoom resolveRoom(const SceneDesc& scene, const MediumProperties& medium, std::vector<std::string>* notes) {
    ShoeboxRoom room = scene.room;
    for (int k = 0; k < 6; ++k) {
        if (!scene.materials[k]) continue;
        materials::ResolvedInfo info;
        room.surfaces[k] = materials::resolve(*scene.materials[k], medium, &info);
        if (notes)
            for (const auto& n : info.notes)
                if (std::find(notes->begin(), notes->end(), n) == notes->end()) notes->push_back(n);
    }
    if (medium.liquid && medium.freeSurface && medium.propagates) {
        // Free surface of the liquid at the ceiling: liquid against the gas above it (air, 20 C, 1 atm:
        // rho c ~ 413 rayl, 3600x below water). A fluid half-space with this tiny impedance reflects
        // almost everything, with the pressure inverted (pressure-release boundary).
        SurfaceMaterial& top = room.surfaces[5];
        top = SurfaceMaterial{};
        top.name = "free_surface";
        top.halfSpace.enabled = true;
        top.angleDependent = true;
        top.halfSpace.densityRatio = 1.204 / medium.density.value;
        top.halfSpace.longitudinalRatio = 343.2 / medium.speedOfSound.value;
        top.halfSpace.shearRatio = 0.0;
        top.reflectionSign = -1.0;
        top.scattering = filledBands(0.05); // a calm surface: edge diffraction only (same floor as smooth walls)
        const double a = materials::model::parisAverage([&](double u) { return SurfaceMaterial::halfSpaceAbsorption(top.halfSpace, u); });
        top.absorption = filledBands(a);
    }
    for (int k = 0; k < 6; ++k)
        if (scene.fixedSurfaces[static_cast<std::size_t>(k)]) room.surfaces[k] = *scene.fixedSurfaces[static_cast<std::size_t>(k)];
    return room;
}

SimulationResult simulate(const SceneDesc& sceneIn) {
    const auto& lay = sceneIn.liquidLayer;
    if (lay.enabled) {
        if (geometry::isRectangular(sceneIn.shape) && lay.depthM > 0.0 && lay.depthM < sceneIn.room.size.z)
            return layer::simulate(sceneIn);
        // Filled to the ceiling (or deeper): the whole room is liquid, with its surface at the ceiling.
        SceneDesc full = sceneIn;
        full.liquidLayer.enabled = false;
        if (lay.depthM >= sceneIn.room.size.z) {
            full.medium = lay.liquid;
            full.medium.pressurePa = sceneIn.medium.pressurePa;
            full.medium.freeSurface = true;
        }
        auto r = simulate(full);
        if (!geometry::isRectangular(sceneIn.shape))
            r.warnings.push_back("A liquid layer is simulated only in rectangular rooms; this shape is simulated without it.");
        return r;
    }
    const auto t0 = std::chrono::steady_clock::now();
    SimulationResult res;
    res.medium = computeMedium(sceneIn.medium);
    res.warnings = res.medium.notes;
    // Work on a copy whose room holds the materials resolved for this medium.
    SceneDesc scene = sceneIn;
    const CreativeSettings& cre = sceneIn.creative;
    scene.room = resolveRoom(sceneIn, res.medium, &res.warnings);
    scene.room.size = geometry::effectiveSize(scene.shape.kind, scene.room.size);
    creative::applyGeometry(scene, cre);                 // CREATIVE: room scale (no-op in PHYSICAL mode)
    creative::applyMedium(res.medium, cre);              // CREATIVE: speed of sound, medium losses, decay stretch
    creative::applySurfaces(scene.room, cre);            // CREATIVE: wall absorption, tilt, decay stretch
    res.room = scene.room;
    res.creativeActive = cre.active();
    const bool frozen = cre.enabled && cre.freeze;
    const double fs = scene.sampleRate;
    const auto& sim = scene.simulation;

    // Stage 6: shapes other than the rectangular box are simulated on their mesh.
    if (!geometry::isRectangular(scene.shape)) res.mesh = geometry::buildRoomMesh(scene.shape, scene.room.size);
    const geometry::RoomMesh* mesh = res.mesh.get();
    std::array<double, 6> slotAreas{};
    if (mesh) {
        res.volume = mesh->volume();
        res.surfaceArea = mesh->totalArea();
        slotAreas = mesh->slotAreas();
    } else {
        res.volume = scene.room.volume();
        res.surfaceArea = scene.room.totalSurfaceArea();
        for (int k = 0; k < 6; ++k) slotAreas[static_cast<std::size_t>(k)] = scene.room.surfaceArea(k);
    }
    auto inside = [&](const Vec3& p) { return mesh ? mesh->contains(p) : scene.room.contains(p); };
    auto wallDistance = [&](const Vec3& p) {
        if (mesh) return mesh->distanceToSurface(p);
        const Vec3 L = scene.room.size;
        return std::min({p.x, p.y, p.z, L.x - p.x, L.y - p.y, L.z - p.z});
    };

    if (!inside(scene.source.position)) throw std::runtime_error("source must be inside the room");
    for (const auto& r : scene.receivers)
        if (!inside(r.position)) throw std::runtime_error("receiver '" + r.name + "' must be inside the room");

    if (!res.medium.propagates) {
        // Vacuum (or invalid state): exact silence on the simulated path. No fake reverb.
        res.silent = true;
        res.lengthS = 0.1;
        const auto n = static_cast<std::size_t>(res.lengthS * fs);
        for (const auto& r : scene.receivers) {
            ReceiverResult rr;
            rr.name = r.name;
            rr.early.assign(n, 0.0); rr.late.assign(n, 0.0); rr.ir.assign(n, 0.0);
            res.receivers.push_back(std::move(rr));
        }
        return res;
    }

    // IR length. With an explicit maxTimeS it is used as given. Otherwise the rays are traced for
    // an upper bound of the decay time and the IR is then cut where the simulated late energy
    // has really decayed by 60 dB (plus a margin): diffuse-field formulas such as Eyring
    // underestimate the decay of rooms with unevenly distributed absorption and smooth walls.
    const bool automaticLength = sim.maxTimeS <= 0.0;
    double traceLength = sim.maxTimeS;
    if (automaticLength) {
        double tmax = 0.0;
        for (std::size_t b = 0; b < kNumBands; ++b)
            tmax = std::max({tmax, eyringT60(res.volume, slotAreas, scene.room, res.medium, b), axialDecayBoundT60(scene.room, res.medium, b)});
        traceLength = std::clamp(1.2 * tmax + 0.1, kMinIrLengthS, kMaxIrLengthS);
    }
    if (frozen) traceLength = std::max(traceLength, std::min(cre.freezeTimeS, creative::kFreezeLengthS) + 0.05);

    double radius = sim.receiverRadiusM;
    if (radius <= 0.0) {
        // Automatic: volume/ray-count rule, but never larger than 1 m or 90 % of the distance
        // from any receiver to the nearest surface (the detector must stay inside the room).
        radius = std::min(automaticReceiverRadius(res.volume, sim.rayCount), 1.0);
        for (const auto& r : scene.receivers) radius = std::min(radius, 0.9 * wallDistance(r.position));
        radius = std::max(radius, 0.05);
    }
    for (const auto& r : scene.receivers)
        if (wallDistance(r.position) < radius)
            res.warnings.push_back("Receiver '" + r.name + "' is closer to a wall than the detector radius; late energy near it is less accurate.");

    auto since = [](std::chrono::steady_clock::time_point a) { return std::chrono::duration<double>(std::chrono::steady_clock::now() - a).count(); };
    auto tStage = std::chrono::steady_clock::now();
    std::vector<std::vector<Arrival>> curvedEchoes;
    auto trace = [&](double len) {
        curvedEchoes.clear();
        res.rayStats = {};
        return mesh ? traceRaysMesh(scene, *mesh, res.medium, len, radius, sim.imageSourceOrder, &res.rayStats, &curvedEchoes)
                    : traceRays(scene, res.medium, len, radius, sim.imageSourceOrder, &res.rayStats);
    };
    auto checkCancel = [&] { if (sim.cancelled()) throw SimulationCancelled(); };
    auto histograms = trace(traceLength);
    checkCancel();
    if (automaticLength && !frozen) {
        // The diffuse-field bounds above can be far too short when the walls absorb strongly at some angles
        // and hardly at others (e.g. a liquid against walls with total reflection beyond the critical angle):
        // energy travelling at those angles decays much more slowly. If the traced histogram has not decayed
        // by 60 dB, trace again for the decay time measured at its end (at most twice, up to the 15 s limit).
        for (int pass = 0; pass < 2 && traceLength < kMaxIrLengthS; ++pass) {
            bool reached = true;
            for (const auto& h : histograms) reached = reached && decayTimeToLevel(h, -60.0) >= 0.0;
            if (reached) break;
            double t60 = 0.0;
            for (const auto& h : histograms) t60 = std::max(t60, tailDecayT60(h));
            const double longer = t60 > 0.0 ? 1.2 * t60 + 0.1 : 2.0 * traceLength;
            traceLength = std::clamp(longer, 1.5 * traceLength, kMaxIrLengthS);
            histograms = trace(traceLength);
            checkCancel();
        }
    }
    if (res.rayStats.lostRays > sim.rayCount / 1000)
        res.warnings.push_back("Some rays left the room mesh through numerical gaps; the late energy may be slightly low.");

    res.stageTimes.trace = since(tStage);
    double length = traceLength;
    if (frozen) {
        // CREATIVE freeze: the diffuse tail holds its level from the freeze moment on.
        for (auto& h : histograms) creative::freezeHistogram(h, cre.freezeTimeS);
        length = creative::kFreezeLengthS;
    } else if (automaticLength) {
        double t60 = 0.0;
        bool reached = true;
        for (const auto& h : histograms) {
            const double t = decayTimeToLevel(h, -60.0);
            if (t < 0.0) reached = false; else t60 = std::max(t60, t);
        }
        // 10 % + 50 ms beyond the -60 dB point; never longer than traced.
        if (reached) length = std::clamp(1.1 * t60 + 0.05, kMinIrLengthS, traceLength);
        else if (traceLength >= kMaxIrLengthS)
            res.warnings.push_back("The decay is longer than the 15 s impulse-response limit; the tail is cut at 15 s.");
    }
    const auto nGeo = static_cast<std::size_t>(std::ceil(length * fs));

    // Receivers are independent: render them in parallel.
    res.receivers.resize(scene.receivers.size());
    auto renderReceiver = [&](std::size_t i) {
        const auto& r = scene.receivers[i];
        ReceiverResult& rr = res.receivers[i];
        const auto tr0 = std::chrono::steady_clock::now();
        rr.name = r.name;
        rr.arrivals = mesh ? computeMeshImageSources(*mesh, scene.room.surfaces, res.medium, scene.source.position, r.position,
                                                     sim.imageSourceOrder)
                           : computeImageSources(scene.room, res.medium, scene.source.position, r.position, sim.imageSourceOrder);
        // The specular arrivals end long before the response does (order 2-3: well under a second in all
        // but enormous rooms): render them, and filter them later, only up to the last one plus a margin for
        // the ringing of the zero-phase band and crossover filters; the rest is zero (resized at the end).
        auto earlyLength = [&](const std::vector<Arrival>& a) {
            double last = 0.0;
            for (const auto& x : a) last = std::max(last, x.timeS);
            return std::min(nGeo, static_cast<std::size_t>(std::ceil((last + kEarlyRingMarginS) * fs)));
        };
        if (mesh && i < curvedEchoes.size()) {
            // Echoes from curved surfaces (ray-traced, coherent): rendered as impulses with the image sources.
            auto all = rr.arrivals;
            all.insert(all.end(), curvedEchoes[i].begin(), curvedEchoes[i].end());
            rr.early = renderArrivals(all, fs, earlyLength(all));
        } else {
            rr.early = renderArrivals(rr.arrivals, fs, earlyLength(rr.arrivals));
        }
        if (i == 0) res.stageTimes.early = since(tr0);
        const auto tr1 = std::chrono::steady_clock::now();
        rr.histogram = histograms[i];
        // Different seed per receiver: spaced microphones see decorrelated diffuse fields.
        // CREATIVE reflection density k: the density law 4 pi c^3 t^2 / V is multiplied by k, and for
        // k < 1 its ceiling too, so the tail really becomes sparse (individual reflections audible).
        const double density = cre.enabled ? std::clamp(cre.reflectionDensity, 0.001, 100.0) : 1.0;
        rr.late = synthesizeLate(rr.histogram, fs, nGeo, res.volume / density, res.medium.speedOfSound.value,
                                 sim.seed * 7919u + i, 20000.0 * std::min(1.0, density));
        if (i == 0) res.stageTimes.late = since(tr1);
    };
    std::vector<std::future<void>> jobs;
    for (std::size_t i = 1; i < scene.receivers.size(); ++i) jobs.push_back(std::async(std::launch::async, renderReceiver, i));
    renderReceiver(0);
    for (auto& j : jobs) j.get();
    checkCancel();

    tStage = std::chrono::steady_clock::now();
    std::size_t n = nGeo;
    // Wave model room: the room itself, or for other shapes an equivalent box (same volume, same proportions
    // as the bounding box, same materials): an approximation of mode density and decay, not of the exact
    // mode frequencies and shapes of that geometry (docs/adr/0007).
    ShoeboxRoom modalRoom = scene.room;
    Vec3 modalOrigin{}, modalScale{1, 1, 1};
    if (mesh) {
        const Vec3 bb = mesh->boundsMax() - mesh->boundsMin();
        const double k = std::cbrt(res.volume / (bb.x * bb.y * bb.z));
        modalRoom.size = bb * k;
        modalOrigin = mesh->boundsMin();
        modalScale = {k, k, k};
    }
    auto toModal = [&](const Vec3& p) {
        const Vec3 q = p - modalOrigin;
        return Vec3{q.x * modalScale.x, q.y * modalScale.y, q.z * modalScale.z};
    };
    // A frozen tail is held by the geometric model in every band; the modes would keep decaying
    // under it, so the wave model is not used then (CREATIVE freeze only).
    bool useWaveModel = sim.waveModel && !frozen;
    if (useWaveModel) {
        // In enormous rooms (CREATIVE scale) the modes below the crossover are so dense that the field
        // there is diffuse: the geometric model is valid and the mode sum would cost seconds-minutes.
        const double xoHz = sim.crossoverHz > 0.0 ? sim.crossoverHz : automaticCrossoverHz(modalRoom, res.medium);
        const double edge = Crossover{xoHz, 0.5}.lowPassEdgeHz();
        const double pairs = expectedModeCount(modalRoom, res.medium.speedOfSound.value, 1.5 * edge) *
                             (edge * 4.0 * static_cast<double>(nGeo) / fs);
        if (pairs > kMaxModalPairs) {
            useWaveModel = false;
            res.warnings.push_back("Room modes are too dense for the wave model (very large room): the geometric model is used in all bands.");
        }
    }
    if (useWaveModel) {
        if (mesh) {
            res.modesApproximate = true;
            res.warnings.push_back("Room modes of this shape are approximated by an equivalent box of the same volume and proportions.");
        }
        // Hybrid model (stage 5, docs/adr/0006): room modes below the crossover, geometric model above.
        // Amplitude-complementary zero-phase crossover: modal * low + geometric * high.
        const Crossover xo{sim.crossoverHz > 0.0 ? sim.crossoverHz : automaticCrossoverHz(modalRoom, res.medium), 0.5};
        res.crossoverHz = xo.frequencyHz;
        const double c = res.medium.speedOfSound.value;
        // Low-frequency modes can ring longer than the geometric tail (e.g. axial modes between hard walls):
        // render them over their own decay and cut where the whole response has decayed by 60 dB.
        std::size_t nModal = nGeo;
        double slowest = 0.0;
        if (automaticLength) {
            for (const auto& m : dampedShoeboxModes(modalRoom, res.medium, xo.lowPassEdgeHz())) slowest = std::max(slowest, m.t60S());
            const double lm = std::clamp(1.1 * slowest + 0.05, length, kMaxIrLengthS);
            nModal = std::max(nGeo, static_cast<std::size_t>(std::ceil(lm * fs)));
        }
        res.maxModeHz = chooseMaxModeHz(modalRoom, c, xo, fs, nModal, scene.receivers.size());
        res.modes = dampedShoeboxModes(modalRoom, res.medium, res.maxModeHz);
        std::vector<Vec3> positions;
        for (const auto& r : scene.receivers) positions.push_back(toModal(r.position));
        auto modal = renderModalLowpass(res.modes, modalRoom, res.medium, toModal(scene.source.position), positions, fs, nModal, xo,
                                        sim.threads, sim.cancel);
        checkCancel();
        for (std::size_t i = 0; i < res.receivers.size(); ++i) {
            auto& rr = res.receivers[i];
            rr.early = highPass(rr.early, fs, xo);
            rr.late = highPass(rr.late, fs, xo);
            rr.modal = std::move(modal[i]);
        }
        if (automaticLength && nModal > nGeo) {
            // Cut 50 ms after the point where the energy still to come is 60 dB below the total (worst receiver).
            std::size_t cut = nGeo;
            for (const auto& rr : res.receivers) {
                double total = 0.0;
                for (double v : rr.early) total += v * v;
                for (std::size_t k = 0; k < nGeo; ++k) total += rr.late[k] * rr.late[k];
                for (double v : rr.modal) total += v * v;
                // Modes that ring longer than the 15 s limit: the energy after the cut (exponential
                // decay with the slowest mode's rate, from the level of the last 0.5 s) counts too.
                double beyond = 0.0;
                if (1.1 * slowest + 0.05 > kMaxIrLengthS && slowest > 0.0) {
                    const std::size_t w = std::min(nModal - nGeo, static_cast<std::size_t>(0.5 * fs));
                    double e = 0.0;
                    for (std::size_t k = nModal - w; k < nModal; ++k) e += rr.modal[k] * rr.modal[k];
                    const double tau = slowest / (6.0 * std::log(10.0)); // energy time constant, s
                    if (w > 0) beyond = e / static_cast<double>(w) * tau * fs;
                }
                total += beyond;
                const double threshold = total * 1e-6;
                double remaining = beyond;
                std::size_t k = nModal;
                while (k > nGeo) {
                    const double v = rr.modal[k - 1];
                    if (remaining + v * v > threshold) break;
                    remaining += v * v;
                    --k;
                }
                cut = std::max(cut, k);
            }
            n = std::min(nModal, cut + static_cast<std::size_t>(0.05 * fs));
            const std::string cutNote = "The decay is longer than the 15 s impulse-response limit; the tail is cut at 15 s.";
            if (n > nGeo && n >= static_cast<std::size_t>(kMaxIrLengthS * fs) - 1 &&
                std::find(res.warnings.begin(), res.warnings.end(), cutNote) == res.warnings.end())
                res.warnings.push_back(cutNote);
        }
        for (auto& rr : res.receivers) rr.modal.resize(n, 0.0);
    }

    res.stageTimes.modal = since(tStage);
    tStage = std::chrono::steady_clock::now();
    res.lengthS = static_cast<double>(n) / fs;
    for (std::size_t i = 0; i < res.receivers.size(); ++i) {
        auto& rr = res.receivers[i];
        rr.early.resize(n, 0.0);
        rr.late.resize(n, 0.0);
        rr.ir.resize(n);
        // Causality: nothing can arrive before the direct sound (time of flight d / c). The zero-phase band
        // filters, the crossover and the smoothing of the late envelope spread energy symmetrically in time,
        // so without this window the wet signal started up to ~10 ms early at about -20 dB (an audible
        // pre-echo on transients). Everything earlier than the direct sound's band-limited kernel is removed,
        // with a short raised-cosine edge.
        double tFirst = (scene.receivers[i].position - scene.source.position).length() / res.medium.speedOfSound.value;
        for (const auto& a : rr.arrivals) tFirst = std::min(tFirst, a.timeS);
        const double first = std::floor(tFirst * fs);
        applyCausalWindow(rr.early, first);
        applyCausalWindow(rr.late, first);
        if (!rr.modal.empty()) applyCausalWindow(rr.modal, first);
        for (std::size_t k = 0; k < n; ++k) rr.ir[k] = rr.early[k] + rr.late[k] + (rr.modal.empty() ? 0.0 : rr.modal[k]);
    }

    if (!frozen && res.lengthS >= kMaxIrLengthS - 1e-6) {
        // The decay did not reach -60 dB within the 15 s limit (warning above): fade the last
        // second instead of cutting the tail abruptly.
        const auto fade = std::min<std::size_t>(static_cast<std::size_t>(fs), res.receivers.front().ir.size());
        for (auto& rr : res.receivers)
            for (auto* v : {&rr.early, &rr.late, &rr.modal, &rr.ir}) {
                const std::size_t n0 = v->size();
                for (std::size_t i = 0; i < std::min(fade, n0); ++i)
                    (*v)[n0 - 1 - i] *= 0.5 - 0.5 * std::cos(constants::pi * static_cast<double>(i) / static_cast<double>(fade));
            }
    }

    if (cre.enabled && cre.irStretch != 1.0) {
        // CREATIVE: band-limited time stretch of the finished response (all parts alike).
        const auto maxN = static_cast<std::size_t>(kMaxIrLengthS * fs);
        std::vector<std::future<void>> sj;
        for (auto& rr : res.receivers)
            for (auto* v : {&rr.early, &rr.late, &rr.modal, &rr.ir})
                if (!v->empty()) sj.push_back(std::async(std::launch::async, [v, &cre, maxN] { *v = creative::stretch(*v, cre.irStretch, maxN); }));
        for (auto& j : sj) j.get();
        res.lengthS = static_cast<double>(res.receivers.front().ir.size()) / fs;
    }

    res.stageTimes.finish = since(tStage);
    res.elapsedS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return res;
}

} // namespace space
