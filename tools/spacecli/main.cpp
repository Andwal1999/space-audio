// spacecli: render a SPACE scene (JSON) to impulse responses, a report and listening examples.
#include "Report.h"
#include "Materials.h"
#include "space/core/Constants.h"
#include "space/core/FFT.h"
#include "space/core/Random.h"
#include "space/core/Wav.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace fs = std::filesystem;
using namespace space;

namespace {

int usage() {
    std::cerr << "usage:\n"
                 "  spacecli render <scene.json> <output-dir> [--input dry.wav]\n"
                 "  spacecli print-scene <scene.json>\n"
                 "  spacecli medium <gas|composition> [tempC] [pressureKPa] [humidity%]\n"
                 "      e.g. spacecli medium helium 20 101.325 0   or   spacecli medium helium:0.8,oxygen:0.2\n"
                 "  spacecli materials            (Markdown table of the built-in material library)\n";
    return 2;
}

std::string readFile(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) throw std::runtime_error("cannot open " + p);
    std::stringstream s; s << f.rdbuf(); return s.str();
}

// --- Dry test signals for listening examples ---
std::vector<double> clicks(double fs) {
    std::vector<double> x(static_cast<std::size_t>(2.0 * fs), 0.0);
    for (double t : {0.0, 0.5, 0.75, 1.0}) x[static_cast<std::size_t>(t * fs) + 10] = 0.9;
    return x;
}
std::vector<double> noiseBurst(double fs) {
    Random rng(7);
    std::vector<double> x(static_cast<std::size_t>(0.25 * fs));
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double env = std::min(1.0, std::min(i / (0.005 * fs), (x.size() - i) / (0.02 * fs)));
        x[i] = 0.5 * env * (2.0 * rng.uniform() - 1.0);
    }
    return x;
}
std::vector<double> drumHits(double fs) {
    Random rng(11);
    std::vector<double> x(static_cast<std::size_t>(2.0 * fs), 0.0);
    const double times[] = {0.0, 0.5, 1.0, 1.25};
    for (int k = 0; k < 4; ++k) {
        const bool snare = k % 2 == 1;
        const auto start = static_cast<std::size_t>(times[k] * fs);
        for (std::size_t i = 0; i < static_cast<std::size_t>(0.3 * fs) && start + i < x.size(); ++i) {
            const double t = i / fs;
            const double body = std::sin(2.0 * constants::pi * (snare ? 190.0 : 55.0 + 60.0 * std::exp(-t * 30.0)) * t) * std::exp(-t * (snare ? 25.0 : 12.0));
            const double noise = snare ? (2.0 * rng.uniform() - 1.0) * std::exp(-t * 18.0) : 0.0;
            x[start + i] += 0.6 * body + 0.4 * noise;
        }
    }
    return x;
}
std::vector<double> sweep(double fs) {
    const double T = 3.0, f1 = 20.0, f2 = std::min(20000.0, 0.45 * fs);
    const double k = std::log(f2 / f1);
    std::vector<double> x(static_cast<std::size_t>(T * fs));
    for (std::size_t i = 0; i < x.size(); ++i) {
        const double t = i / fs;
        const double fade = std::min(1.0, std::min(t / 0.02, (T - t) / 0.02));
        x[i] = 0.5 * fade * std::sin(2.0 * constants::pi * f1 * T / k * (std::exp(t * k / T) - 1.0));
    }
    return x;
}

void writeDemo(const fs::path& dir, const std::string& name, const std::vector<double>& dry,
               const SimulationResult& r, double fs) {
    std::vector<std::vector<double>> wet;
    double peak = 0.0;
    for (const auto& rr : r.receivers) {
        wet.push_back(convolve(dry, rr.ir));
        for (double v : wet.back()) peak = std::max(peak, std::abs(v));
    }
    const double g = peak > 0 ? 0.89 / peak : 1.0; // -1 dBFS
    for (auto& ch : wet) for (auto& v : ch) v *= g;
    std::vector<std::vector<double>> dryOut(wet.size(), dry);
    for (auto& ch : dryOut) ch.resize(wet[0].size(), 0.0);
    writeWavFloat32((dir / (name + "_dry.wav")).string(), dryOut, static_cast<int>(fs));
    writeWavFloat32((dir / (name + "_wet.wav")).string(), wet, static_cast<int>(fs));
}

} // namespace

int printMedium(int argc, char** argv) {
    MediumState st;
    const std::string spec = argv[2];
    MediumType t;
    if (mediumTypeFromString(spec, t) && t != MediumType::Mixture) {
        st.type = t;
    } else {
        st.type = MediumType::Mixture;
        std::stringstream ss(spec);
        std::string item;
        while (std::getline(ss, item, ',')) {
            const auto colon = item.find(':');
            Gas g;
            if (!gas::fromId(item.substr(0, colon), g)) throw std::runtime_error("unknown gas '" + item + "'");
            st.composition.push_back({g, colon == std::string::npos ? 1.0 : std::stod(item.substr(colon + 1))});
        }
        if (st.composition.size() == 1 && st.composition[0].gas == Gas::Air) { st.type = MediumType::Air; st.composition.clear(); }
    }
    if (argc > 3) st.temperatureC = std::stod(argv[3]);
    if (argc > 4) st.pressurePa = std::stod(argv[4]) * 1000.0;
    if (argc > 5) st.relativeHumidityPercent = std::stod(argv[5]);
    const auto m = computeMedium(st);
    auto q = [](const char* n, const Quantity& v, const char* unit) {
        std::cout << "  " << n << " = " << v.value << " " << unit << "  [" << toString(v.confidence) << "]\n";
    };
    std::cout << "medium: " << spec << ", " << st.temperatureC << " C, " << st.pressurePa / 1000.0 << " kPa, RH "
              << st.relativeHumidityPercent << " %\n";
    if (!m.propagates) std::cout << "  no acoustic propagation\n";
    std::cout << "  composition:";
    for (const auto& c : m.composition) std::cout << " " << gas::id(c.gas) << "=" << c.fraction;
    std::cout << "\n";
    q("speed of sound", m.speedOfSound, "m/s");
    q("density", m.density, "kg/m3");
    q("impedance rho*c", m.characteristicImpedance, "Pa s/m");
    q("gamma", m.heatCapacityRatio, "");
    q("cp", m.specificHeatCp, "J/(kg K)");
    q("Z", m.compressibility, "");
    q("viscosity", m.viscosity, "Pa s");
    q("thermal conductivity", m.thermalConductivity, "W/(m K)");
    for (const auto& r : m.relaxations)
        std::cout << "  relaxation " << r.name << ": f_r = " << r.frequencyHz << " Hz, strength = " << r.strength << "\n";
    std::cout << "  attenuation [dB/m]:";
    for (std::size_t b = 0; b < kNumBands; ++b) std::cout << " " << kBandNames[b] << "=" << m.attenuationDbPerM[b];
    std::cout << "\n";
    for (const auto& n : m.notes) std::cout << "  note: " << n << "\n";
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "materials") {
        try { std::cout << spacecli::materialsMarkdown(); return 0; }
        catch (const std::exception& e) { std::cerr << "error: " << e.what() << "\n"; return 1; }
    }
    if (argc < 3) return usage();
    const std::string cmd = argv[1];
    try {
        if (cmd == "medium") return printMedium(argc, argv);
        SceneDesc scene = sceneFromJson(readFile(argv[2]));
        if (cmd == "print-scene") { std::cout << sceneToJson(scene) << "\n"; return 0; }
        if (cmd != "render" || argc < 4) return usage();
        const fs::path out = argv[3];
        std::string input;
        for (int i = 4; i + 1 < argc; ++i) if (std::string(argv[i]) == "--input") input = argv[i + 1];
        fs::create_directories(out / "demo");

        const auto r = simulate(scene);
        const double fs_ = scene.sampleRate;
        std::vector<std::vector<double>> ir, early, late;
        for (const auto& rr : r.receivers) { ir.push_back(rr.ir); early.push_back(rr.early); late.push_back(rr.late); }
        writeWavFloat32((out / "ir.wav").string(), ir, static_cast<int>(fs_));
        writeWavFloat32((out / "ir_early.wav").string(), early, static_cast<int>(fs_));
        writeWavFloat32((out / "ir_late.wav").string(), late, static_cast<int>(fs_));
        if (r.crossoverHz > 0.0) {
            std::vector<std::vector<double>> modal;
            for (const auto& rr : r.receivers) modal.push_back(rr.modal);
            writeWavFloat32((out / "ir_modal.wav").string(), modal, static_cast<int>(fs_));
        }
        std::ofstream(out / "report.md") << spacecli::reportMarkdown(scene, r);
        std::ofstream(out / "report.json") << spacecli::reportJson(scene, r);

        if (!r.silent) {
            writeDemo(out / "demo", "clicks", clicks(fs_), r, fs_);
            writeDemo(out / "demo", "noise_burst", noiseBurst(fs_), r, fs_);
            writeDemo(out / "demo", "drums", drumHits(fs_), r, fs_);
            writeDemo(out / "demo", "sweep", sweep(fs_), r, fs_);
            if (!input.empty()) {
                std::vector<std::vector<double>> in; int inRate = 0;
                if (!readWav(input, in, inRate)) throw std::runtime_error("cannot read " + input);
                if (inRate != static_cast<int>(fs_)) throw std::runtime_error("input sample rate must equal scene sampleRate");
                std::vector<double> mono(in[0].size(), 0.0);
                for (const auto& ch : in) for (std::size_t i = 0; i < mono.size(); ++i) mono[i] += ch[i] / in.size();
                writeDemo(out / "demo", "input", mono, r, fs_);
            }
        }
        std::cout << "rendered '" << scene.name << "' in " << r.elapsedS << " s -> " << out.string() << "\n";
        for (const auto& w : r.warnings) std::cout << "note: " << w << "\n";
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
