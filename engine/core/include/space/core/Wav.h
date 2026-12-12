#pragma once
#include <string>
#include <vector>

namespace space {

/** Write a 32-bit float WAV. channels[c][n]; all channels must have equal length. */
bool writeWavFloat32(const std::string& path, const std::vector<std::vector<double>>& channels, int sampleRate);

/** Read a PCM16/24/32 or float32 WAV into doubles. Returns false on unsupported files. */
bool readWav(const std::string& path, std::vector<std::vector<double>>& channels, int& sampleRate);

} // namespace space
