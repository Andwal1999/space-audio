#include "VisualSnapshot.h"
#include <algorithm>
#include <cmath>

namespace spacereverb {

VisualSnapshotPtr makeVisualSnapshot(const space::SceneDesc& scene, const space::SimulationResult& result,
                                     bool draft, int sequence) {
    auto s = std::make_shared<VisualSnapshot>();
    s->sequence = sequence;
    s->draft = draft;
    s->silent = result.silent;
    s->scene = scene;
    s->scene.room = result.room; // materials resolved for this medium (what the simulation used)
    // CREATIVE room scale: the simulation ran in the scaled room. The 3D view keeps drawing the room
    // in the units of the parameters, so positions are mapped back and the scale is shown as text.
    if (scene.creative.enabled && scene.creative.roomScale != 1.0) s->roomScale = scene.creative.roomScale;
    s->scene.room.size = scene.room.size;
    for (std::size_t k = 0; k < s->scene.room.surfaces.size(); ++k)  // show the Polish material name
        if (scene.materials[k] && !scene.materials[k]->namePl.empty()) s->scene.room.surfaces[k].name = scene.materials[k]->namePl;
    s->medium = result.medium;
    s->lengthS = result.lengthS;
    s->elapsedS = result.elapsedS;
    s->sampleRate = scene.sampleRate;
    s->warnings = result.warnings;
    s->creativeActive = result.creativeActive;
    s->mesh = result.mesh;
    s->volume = result.volume;
    s->surfaceArea = result.surfaceArea;
    s->modesApproximate = result.modesApproximate;
    if (result.silent || result.receivers.empty()) return s;

    const auto& rec = result.receivers.front();
    s->arrivals = rec.arrivals;
    if (s->roomScale != 1.0)
        for (auto& a : s->arrivals) {
            a.imagePosition = a.imagePosition * (1.0 / s->roomScale);
            for (auto& q : a.reflectionPoints) q = q * (1.0 / s->roomScale);
        }

    const auto& ir = rec.ir;
    const double fs = scene.sampleRate;
    const auto binLen = static_cast<std::size_t>(std::max(1.0, std::round(s->binS * fs)));
    const std::size_t bins = (ir.size() + binLen - 1) / binLen;

    double peak = 0.0;
    for (double v : ir) peak = std::max(peak, std::abs(v));
    if (peak <= 0.0) return s;

    const auto edc = space::energyDecayCurveDb(ir);
    s->envelopeDb.resize(bins);
    s->edcDb.resize(bins);
    for (std::size_t b = 0; b < bins; ++b) {
        const std::size_t from = b * binLen, to = std::min(ir.size(), from + binLen);
        double m = 0.0;
        for (std::size_t i = from; i < to; ++i) m = std::max(m, std::abs(ir[i]));
        s->envelopeDb[b] = static_cast<float>(20.0 * std::log10(std::max(m / peak, 1e-9)));
        s->edcDb[b] = static_cast<float>(from < edc.size() ? std::max(edc[from], -200.0) : -200.0);
    }

    s->decay = space::analyseDecay(ir, fs);

    // Schroeder frequency from the computed T30 at 500 Hz (fallback: 1 kHz).
    double t60 = s->decay[3].t30S;
    if (!(t60 > 0.0)) t60 = s->decay[4].t30S;
    if (t60 > 0.0) s->schroederHz = space::schroederFrequency(t60, result.volume > 0 ? result.volume : scene.room.volume());
    // The modes that are really in the sound: those of the wave model below the crossover.
    s->crossoverHz = result.crossoverHz;
    for (const auto& m : result.modes) {
        if (m.mode.frequencyHz > result.crossoverHz) break;
        s->modes.push_back(m.mode);
    }
    return s;
}

} // namespace spacereverb
