#pragma once
#include "space/acoustics/ImageSource.h"
#include "space/acoustics/RayTracer.h"
#include "space/acoustics/Scene.h"
#include "space/physics/Medium.h"

namespace space {

struct SimulationResult;

/**
 * LIQUID LAYER: a liquid from the floor up to a depth h, a gas (or vacuum) above it, one flat surface between
 * them (docs/medium-model.md, "Liquid layer"; docs/reports/audit-2026-12.md).
 *
 * Physics of the surface (two fluids, plane wave, no viscosity at the boundary):
 *   Snell:        sin(t2) / c2 = sin(t1) / c1
 *   reflection:   R = (Z2 cos t1 - Z1 cos t2) / (Z2 cos t1 + Z1 cos t2),  Z = rho c
 *   transmission: energy through the surface T = 1 - |R|^2 (0 beyond the critical angle asin(c1 / c2)),
 *                 pressure p2 = (1 + R) p1.
 * Air -> water: Z ratio ~3600, critical angle 13.4 deg, T(0) = 1.1e-3 (-29.5 dB), pressure doubles (+6 dB).
 * Water -> air: same T, the pressure falls to 5.6e-4 (-65 dB): almost nothing is heard through the surface.
 */
namespace layer {

/** Energy transmission coefficient for a plane wave from fluid 1 to fluid 2 at cos(incidence) = u. */
double energyTransmission(double z1, double c1, double z2, double c2, double u);
/** Pressure reflection coefficient (real; -1..1) from fluid 1 against fluid 2 at cos(incidence) = u. */
double pressureReflection(double z1, double c1, double z2, double c2, double u);

/**
 * Refracted path from a point at height hs above (or depth below) the surface to a point hr on the other side,
 * horizontal distance rho, wave speeds cs (source side) and cr: angles from the surface normal, travel time,
 * and the geometric spreading factor G (energy: |p|^2 = T * (Zr/Zs) * G for a source normalised to 1 at 1 m in
 * its own medium; G = 1/d^2 without a change of medium).
 */
struct RefractedPath {
    double sinS = 0, cosS = 1, sinR = 0, cosR = 1;
    double timeS = 0, lengthS = 0, lengthR = 0;   // time, path lengths on each side
    double spreading = 0;
};
RefractedPath refractedPath(double hs, double hr, double rho, double cs, double cr);

/**
 * Whole simulation of a scene with an enabled liquid layer (rectangular room). Same result structure as
 * simulate(); called by simulate().
 */
SimulationResult simulate(const SceneDesc& scene);

} // namespace layer
} // namespace space
