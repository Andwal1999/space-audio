#pragma once
#include "space/acoustics/Scene.h"
#include <array>
#include <vector>

namespace space {

/** One specular path found by the image-source method. */
struct Arrival {
    double timeS = 0;
    double distanceM = 0;
    int order = 0;
    Vec3 imagePosition;
    BandArray amplitude{};  ///< pressure amplitude per band, normalised so that the direct sound at 1 m = 1
};

/**
 * Allen-Berkley image sources of a shoebox room up to the given reflection order.
 * Each reflection multiplies the band amplitude by sqrt((1 - alpha)(1 - s)): only the specular
 * part of the reflected energy is kept here; the scattered part is handled by the ray tracer.
 */
std::vector<Arrival> computeImageSources(const ShoeboxRoom& room, const MediumProperties& medium,
                                         const Vec3& source, const Vec3& receiver, int maxOrder);

/**
 * Render arrivals into a broadband signal. Each arrival is a band-limited fractional-delay impulse;
 * band amplitudes are applied through the complementary octave filter bank.
 */
std::vector<double> renderArrivals(const std::vector<Arrival>& arrivals, double sampleRate, std::size_t length);

} // namespace space
