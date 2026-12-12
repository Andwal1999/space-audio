#pragma once
#include "space/acoustics/Analysis.h"
#include "space/acoustics/ImageSource.h"
#include "space/acoustics/Modes.h"
#include "space/acoustics/Scene.h"
#include "space/acoustics/Simulator.h"
#include <memory>
#include <string>
#include <vector>

namespace spacereverb {

/**
 * Everything the editor may draw about the last simulation, copied out of the engine result by the
 * simulation worker. Immutable once published: the editor holds it through shared_ptr<const>.
 * The audio thread never touches it. Only values the engine actually computed are in here.
 */
struct VisualSnapshot {
    int sequence = 0;
    bool draft = true;
    bool silent = false;              ///< vacuum: nothing propagates
    space::SceneDesc scene;           ///< the exact scene that was simulated
    space::MediumProperties medium;
    double lengthS = 0;
    double elapsedS = 0;
    double sampleRate = 48000;
    std::vector<std::string> warnings;
    /** CREATIVE mode changed the result (not a physical prediction). */
    bool creativeActive = false;
    /** CREATIVE room scale used by the simulation (1 = none). scene.room.size is the unscaled size. */
    double roomScale = 1.0;
    double simulatedVolume() const { return scene.room.volume() * roomScale * roomScale * roomScale; }

    /** Specular paths of the first receiver (image-source method). */
    std::vector<space::Arrival> arrivals;

    /** Peak |IR| per bin of `binS` seconds, first receiver, in dB re the overall peak. */
    double binS = 0.001;
    std::vector<float> envelopeDb;
    /** Broadband Schroeder energy decay curve in dB, same bins. */
    std::vector<float> edcDb;
    std::array<space::DecayParameters, space::kNumBands> decay{};

    /** Room modes rendered by the wave model, up to the crossover frequency (empty without the wave model). */
    std::vector<space::RoomMode> modes;
    double crossoverHz = 0;
    double schroederHz = 0;
    bool modesApproximate = false;    ///< modes of an equivalent box (room shapes other than the box)

    /** Stage 6: simulated room shape. */
    std::shared_ptr<const space::geometry::RoomMesh> mesh;  ///< null for the rectangular box
    double volume = 0;                ///< m^3
    double surfaceArea = 0;           ///< m^2
};

using VisualSnapshotPtr = std::shared_ptr<const VisualSnapshot>;

/** Build a snapshot from a finished simulation (worker thread). */
VisualSnapshotPtr makeVisualSnapshot(const space::SceneDesc& scene, const space::SimulationResult& result,
                                     bool draft, int sequence);

} // namespace spacereverb
