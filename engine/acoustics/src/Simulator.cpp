#include "space/acoustics/Simulator.h"
#include "space/acoustics/Analysis.h"
#include "space/acoustics/LateSynthesis.h"
#include "space/materials/Resolve.h"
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

double decayTimeToLevel(const EnergyHistogram& h, double levelDb) {
    if (h.bins.empty()) return 0.0;
    double worst = 0.0;
    for (std::size_t b = 0; b < kNumBands; ++b) {
        double bandTotal = 0.0;
        for (const auto& bin : h.bins) bandTotal += bin[b];
        if (bandTotal <= 0.0) continue;
        // Schroeder integration: the first bin whose remaining energy is below the level.
        const double threshold = bandTotal * std::pow(10.0, levelDb / 10.0);
        double remaining = bandTotal;
        std::size_t i = 0;
        for (; i < h.bins.size(); ++i) {
            if (remaining <= threshold) break;
            remaining -= h.bins[i][b];
        }
        if (remaining > threshold) return -1.0; // not reached within the histogram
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
    return room;
}

SimulationResult simulate(const SceneDesc& sceneIn) {
    const auto t0 = std::chrono::steady_clock::now();
    SimulationResult res;
    res.medium = computeMedium(sceneIn.medium);
    res.warnings = res.medium.notes;
    // Work on a copy whose room holds the materials resolved for this medium.
    SceneDesc scene = sceneIn;
    scene.room = resolveRoom(sceneIn, res.medium, &res.warnings);
    res.room = scene.room;
    const double fs = scene.sampleRate;
    const auto& sim = scene.simulation;

    if (!scene.room.contains(scene.source.position)) throw std::runtime_error("source must be inside the room");
    for (const auto& r : scene.receivers)
        if (!scene.room.contains(r.position)) throw std::runtime_error("receiver '" + r.name + "' must be inside the room");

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
            tmax = std::max({tmax, eyringT60(scene.room, res.medium, b), axialDecayBoundT60(scene.room, res.medium, b)});
        traceLength = std::clamp(1.2 * tmax + 0.1, kMinIrLengthS, kMaxIrLengthS);
    }

    double radius = sim.receiverRadiusM;
    if (radius <= 0.0) {
        // Automatic: volume/ray-count rule, but never larger than 1 m or 90 % of the distance
        // from any receiver to the nearest surface (the detector must stay inside the room).
        radius = std::min(automaticReceiverRadius(scene.room.volume(), sim.rayCount), 1.0);
        for (const auto& r : scene.receivers) {
            const Vec3 p = r.position, L = scene.room.size;
            const double dWall = std::min({p.x, p.y, p.z, L.x - p.x, L.y - p.y, L.z - p.z});
            radius = std::min(radius, 0.9 * dWall);
        }
        radius = std::max(radius, 0.05);
    }
    for (const auto& r : scene.receivers)
        if (!scene.room.contains(r.position, radius))
            res.warnings.push_back("Receiver '" + r.name + "' is closer to a wall than the detector radius; late energy near it is less accurate.");

    const auto histograms = traceRays(scene, res.medium, traceLength, radius, sim.imageSourceOrder, &res.rayStats);

    double length = traceLength;
    if (automaticLength) {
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
    res.lengthS = length;
    const auto n = static_cast<std::size_t>(std::ceil(length * fs));

    // Receivers are independent: render them in parallel.
    res.receivers.resize(scene.receivers.size());
    auto renderReceiver = [&](std::size_t i) {
        const auto& r = scene.receivers[i];
        ReceiverResult& rr = res.receivers[i];
        rr.name = r.name;
        rr.arrivals = computeImageSources(scene.room, res.medium, scene.source.position, r.position, sim.imageSourceOrder);
        rr.early = renderArrivals(rr.arrivals, fs, n);
        rr.histogram = histograms[i];
        // Different seed per receiver: spaced microphones see decorrelated diffuse fields.
        rr.late = synthesizeLate(rr.histogram, fs, n, scene.room.volume(), res.medium.speedOfSound.value,
                                 sim.seed * 7919u + i);
        rr.ir.resize(n);
        for (std::size_t k = 0; k < n; ++k) rr.ir[k] = rr.early[k] + rr.late[k];
    };
    std::vector<std::future<void>> jobs;
    for (std::size_t i = 1; i < scene.receivers.size(); ++i) jobs.push_back(std::async(std::launch::async, renderReceiver, i));
    renderReceiver(0);
    for (auto& j : jobs) j.get();

    res.elapsedS = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return res;
}

} // namespace space
