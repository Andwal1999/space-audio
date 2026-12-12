#pragma once
#include "space/acoustics/Simulator.h"
#include <string>

namespace spacecli {
/** Human-readable stage-2 report in Polish (Markdown) and machine-readable JSON. */
std::string reportMarkdown(const space::SceneDesc& scene, const space::SimulationResult& r);
std::string reportJson(const space::SceneDesc& scene, const space::SimulationResult& r);
}
