#include "space/core/Wav.h"
#include <cstdint>
#include <cstring>
#include <fstream>

namespace space {

namespace {
void put32(std::ofstream& f, std::uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); }
void put16(std::ofstream& f, std::uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); }
} // namespace

bool writeWavFloat32(const std::string& path, const std::vector<std::vector<double>>& ch, int sampleRate) {
    if (ch.empty()) return false;
    const std::size_t frames = ch[0].size();
    for (const auto& c : ch) if (c.size() != frames) return false;
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const auto nch = static_cast<std::uint16_t>(ch.size());
    const std::uint32_t dataBytes = static_cast<std::uint32_t>(frames * nch * 4);
    f.write("RIFF", 4); put32(f, 36 + dataBytes); f.write("WAVE", 4);
    f.write("fmt ", 4); put32(f, 16); put16(f, 3 /*IEEE float*/); put16(f, nch);
    put32(f, static_cast<std::uint32_t>(sampleRate));
    put32(f, static_cast<std::uint32_t>(sampleRate) * nch * 4); put16(f, static_cast<std::uint16_t>(nch * 4)); put16(f, 32);
    f.write("data", 4); put32(f, dataBytes);
    for (std::size_t i = 0; i < frames; ++i)
        for (const auto& c : ch) { const float s = static_cast<float>(c[i]); f.write(reinterpret_cast<const char*>(&s), 4); }
    return static_cast<bool>(f);
}

bool readWav(const std::string& path, std::vector<std::vector<double>>& channels, int& sampleRate) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    char id[4]; std::uint32_t size = 0;
    f.read(id, 4); f.read(reinterpret_cast<char*>(&size), 4);
    if (std::memcmp(id, "RIFF", 4) != 0) return false;
    f.read(id, 4);
    if (std::memcmp(id, "WAVE", 4) != 0) return false;
    std::uint16_t format = 0, nch = 0, bits = 0;
    std::uint32_t rate = 0;
    std::vector<char> data;
    while (f.read(id, 4) && f.read(reinterpret_cast<char*>(&size), 4)) {
        if (std::memcmp(id, "fmt ", 4) == 0) {
            std::vector<char> fmt(size);
            f.read(fmt.data(), size);
            std::memcpy(&format, &fmt[0], 2); std::memcpy(&nch, &fmt[2], 2);
            std::memcpy(&rate, &fmt[4], 4); std::memcpy(&bits, &fmt[14], 2);
            if (format == 0xFFFE && size >= 26) std::memcpy(&format, &fmt[24], 2); // WAVE_FORMAT_EXTENSIBLE
        } else if (std::memcmp(id, "data", 4) == 0) {
            data.resize(size);
            f.read(data.data(), size);
        } else {
            f.seekg(size + (size & 1), std::ios::cur);
        }
    }
    if (nch == 0 || data.empty()) return false;
    const int bytes = bits / 8;
    const std::size_t frames = data.size() / (static_cast<std::size_t>(bytes) * nch);
    channels.assign(nch, std::vector<double>(frames));
    for (std::size_t i = 0; i < frames; ++i) {
        for (std::size_t c = 0; c < nch; ++c) {
            const char* p = &data[(i * nch + c) * bytes];
            double v = 0;
            if (format == 3 && bits == 32) { float s; std::memcpy(&s, p, 4); v = s; }
            else if (format == 1 && bits == 16) { std::int16_t s; std::memcpy(&s, p, 2); v = s / 32768.0; }
            else if (format == 1 && bits == 24) {
                std::int32_t s = (static_cast<unsigned char>(p[0])) | (static_cast<unsigned char>(p[1]) << 8) | (static_cast<signed char>(p[2]) << 16);
                v = s / 8388608.0;
            } else if (format == 1 && bits == 32) { std::int32_t s; std::memcpy(&s, p, 4); v = s / 2147483648.0; }
            else return false;
            channels[c][i] = v;
        }
    }
    sampleRate = static_cast<int>(rate);
    return true;
}

} // namespace space
