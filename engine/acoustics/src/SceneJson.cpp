#include <cmath>
#include "space/acoustics/Scene.h"
#include "space/materials/MaterialLibrary.h"
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace space {

using nlohmann::json;

namespace {

Vec3 readVec3(const json& j, const char* what) {
    if (!j.is_array() || j.size() != 3) throw std::runtime_error(std::string(what) + ": expected [x, y, z]");
    return {j[0].get<double>(), j[1].get<double>(), j[2].get<double>()};
}

json writeVec3(const Vec3& v) { return json::array({v.x, v.y, v.z}); }

BandArray readBands(const json& j, const char* what) {
    BandArray a{};
    if (j.is_number()) { a.fill(j.get<double>()); return a; }
    if (!j.is_array() || j.size() != kNumBands)
        throw std::runtime_error(std::string(what) + ": expected a number or 9 octave-band values (63 Hz..16 kHz)");
    for (std::size_t b = 0; b < kNumBands; ++b) a[b] = j[b].get<double>();
    return a;
}

json writeBands(const BandArray& a) { return json(std::vector<double>(a.begin(), a.end())); }

void checkUnit(const BandArray& a, const std::string& what) {
    for (double v : a)
        if (!(v >= 0.0 && v <= 1.0)) throw std::runtime_error(what + ": coefficients must be within 0..1 in physical mode");
}

} // namespace

SceneDesc sceneFromJson(const std::string& text) {
    json j;
    try { j = json::parse(text); } catch (const std::exception& e) { throw std::runtime_error(std::string("JSON parse error: ") + e.what()); }

    SceneDesc s;
    s.name = j.value("name", s.name);
    s.sampleRate = j.value("sampleRate", s.sampleRate);
    if (s.sampleRate < 8000 || s.sampleRate > 384000) throw std::runtime_error("sampleRate must be 8000..384000");

    const json& room = j.at("room");
    s.shape.kind = geometry::shapeFromString(room.value("type", std::string("shoebox")));
    s.room.size = readVec3(room.at("dimensions"), "room.dimensions");
    if (room.contains("shape")) {
        const json& sh = room.at("shape");
        s.shape.cornerRadiusM = sh.value("cornerRadiusM", s.shape.cornerRadiusM);
        s.shape.splayDeg = sh.value("splayDeg", s.shape.splayDeg);
        s.shape.ceilingTiltDeg = sh.value("ceilingTiltDeg", s.shape.ceilingTiltDeg);
        s.shape.vaultFraction = sh.value("vaultFraction", s.shape.vaultFraction);
        s.shape.curvature = sh.value("curvature", s.shape.curvature);
        if (s.shape.cornerRadiusM < 0) throw std::runtime_error("room.shape.cornerRadiusM must be >= 0");
        if (s.shape.vaultFraction < 0 || s.shape.vaultFraction > 0.9) throw std::runtime_error("room.shape.vaultFraction must be 0..0.9");
        if (s.shape.curvature < 0 || s.shape.curvature > 1) throw std::runtime_error("room.shape.curvature must be 0..1");
        if (std::abs(s.shape.splayDeg) > 20) throw std::runtime_error("room.shape.splayDeg must be -20..20");
        if (std::abs(s.shape.ceilingTiltDeg) > 30) throw std::runtime_error("room.shape.ceilingTiltDeg must be -30..30");
    }
    if (s.room.size.x <= 0 || s.room.size.y <= 0 || s.room.size.z <= 0) throw std::runtime_error("room.dimensions must be positive");

    if (j.contains("surfaces")) {
        const json& surf = j.at("surfaces");
        // "all" sets every surface, then named surfaces override.
        for (int i = -1; i < 6; ++i) {
            const std::string key = i < 0 ? "all" : ShoeboxRoom::kSurfaceNames[i];
            if (!surf.contains(key)) continue;
            const json& m = surf.at(key);
            std::optional<materials::MaterialDefinition> def;
            if (m.contains("material")) {
                const json& mj = m.at("material");
                if (mj.is_string()) {
                    const auto* found = materials::MaterialLibrary::builtin().find(mj.get<std::string>());
                    if (!found) throw std::runtime_error("surfaces." + key + ".material: unknown material '" + mj.get<std::string>() + "'");
                    def = *found;
                } else {
                    def = materials::materialFromJson(mj.dump());
                }
            }
            for (int k = (i < 0 ? 0 : i); k < (i < 0 ? 6 : i + 1); ++k) {
                if (def) { s.materials[k] = def; s.room.surfaces[k].name = def->id; continue; }
                s.materials[k].reset();
                auto& dst = s.room.surfaces[k];
                dst.name = m.value("name", dst.name);
                if (m.contains("absorption")) dst.absorption = readBands(m.at("absorption"), "absorption");
                if (m.contains("scattering")) dst.scattering = readBands(m.at("scattering"), "scattering");
            }
        }
    }
    for (int k = 0; k < 6; ++k) {
        checkUnit(s.room.surfaces[k].absorption, std::string("surfaces.") + ShoeboxRoom::kSurfaceNames[k] + ".absorption");
        checkUnit(s.room.surfaces[k].scattering, std::string("surfaces.") + ShoeboxRoom::kSurfaceNames[k] + ".scattering");
    }

    if (j.contains("medium")) {
        const json& m = j.at("medium");
        const std::string type = m.value("type", "air");
        Gas g;
        Liquid lq;
        if (mediumTypeFromString(type, s.medium.type)) {
        } else if (gas::fromId(type, g) && g != Gas::WaterVapour) {
            s.medium = MediumState::pure(g); // e.g. "helium": a pure gas
        } else if (liquid::fromId(type, lq)) {
            s.medium = MediumState::ofLiquid(lq); // e.g. "sea_water", "liquid_nitrogen"
        } else {
            throw std::runtime_error("medium.type: 'air', 'vacuum', 'mixture', 'liquid', a gas id (helium, hydrogen, nitrogen, oxygen, "
                                     "carbon_dioxide, argon, neon, krypton, xenon) or a liquid id (water, sea_water, heavy_water, "
                                     "liquid_nitrogen, liquid_oxygen, liquid_argon, liquid_helium, liquid_hydrogen, lng_methane, "
                                     "lpg_propane, liquid_carbon_dioxide, liquid_ammonia, sulfuric_acid_85, acetic_acid)");
        }
        if (m.contains("liquid")) {
            const std::string lid = m.at("liquid").get<std::string>();
            if (!liquid::fromId(lid, lq)) throw std::runtime_error("medium.liquid: unknown liquid '" + lid + "'");
            const double keepT = s.medium.type == MediumType::Liquid && s.medium.liquid == lq ? s.medium.temperatureC
                                                                                                 : liquid::info(lq).typicalTemperatureC;
            s.medium.type = MediumType::Liquid;
            s.medium.liquid = lq;
            s.medium.temperatureC = keepT;
        }
        if (s.medium.type == MediumType::Liquid) {
            s.medium.salinityPsu = m.value("salinityPsu", s.medium.salinityPsu);
            s.medium.pH = m.value("pH", s.medium.pH);
            s.medium.freeSurface = m.value("freeSurface", s.medium.freeSurface);
            if (!(s.medium.salinityPsu >= 0.0 && s.medium.salinityPsu <= 42.0)) throw std::runtime_error("medium.salinityPsu: 0..42");
        }
        if (m.contains("composition")) {
            // {"helium": 0.8, "oxygen": 0.2} - mole (volume) fractions, normalised by the engine.
            s.medium.type = MediumType::Mixture;
            s.medium.composition.clear();
            for (const auto& [key, val] : m.at("composition").items()) {
                Gas cg;
                if (!gas::fromId(key, cg) || cg == Gas::WaterVapour)
                    throw std::runtime_error("medium.composition: unknown gas '" + key + "' (water vapour comes from humidityPercent)");
                const double x = val.get<double>();
                if (!(x >= 0.0)) throw std::runtime_error("medium.composition: fractions must be >= 0");
                s.medium.composition.push_back({cg, x});
            }
        }
        if (s.medium.type == MediumType::Mixture && s.medium.composition.empty())
            throw std::runtime_error("medium: type 'mixture' needs a 'composition'");
        s.medium.temperatureC = m.value("temperatureC", s.medium.temperatureC);
        s.medium.pressurePa = m.value("pressureKPa", s.medium.pressurePa / 1000.0) * 1000.0;
        s.medium.relativeHumidityPercent = m.value("humidityPercent", s.medium.relativeHumidityPercent);
    }

    if (j.contains("source")) s.source.position = readVec3(j.at("source").at("position"), "source.position");
    if (j.contains("receivers")) {
        s.receivers.clear();
        for (const auto& r : j.at("receivers")) {
            ReceiverDesc rd;
            rd.name = r.value("name", "r" + std::to_string(s.receivers.size()));
            rd.position = readVec3(r.at("position"), "receivers[].position");
            s.receivers.push_back(rd);
        }
        if (s.receivers.empty()) throw std::runtime_error("receivers: at least one receiver is required");
    }

    if (j.contains("simulation")) {
        const json& m = j.at("simulation");
        auto& sim = s.simulation;
        sim.imageSourceOrder = m.value("imageSourceOrder", sim.imageSourceOrder);
        sim.rayCount = m.value("rays", sim.rayCount);
        sim.maxTimeS = m.value("maxTimeS", sim.maxTimeS);
        sim.receiverRadiusM = m.value("receiverRadiusM", sim.receiverRadiusM);
        sim.histogramBinS = m.value("histogramBinS", sim.histogramBinS);
        sim.seed = m.value("seed", sim.seed);
        sim.threads = m.value("threads", sim.threads);
        sim.waveModel = m.value("waveModel", sim.waveModel);
        sim.crossoverHz = m.value("crossoverHz", sim.crossoverHz);
        if (sim.crossoverHz != 0.0 && (sim.crossoverHz < 20.0 || sim.crossoverHz > 1000.0))
            throw std::runtime_error("crossoverHz must be 0 (automatic) or 20..1000 Hz");
        if (sim.imageSourceOrder < 0 || sim.imageSourceOrder > 30) throw std::runtime_error("imageSourceOrder must be 0..30");
        if (sim.rayCount < 0) throw std::runtime_error("rays must be >= 0");
    }

    // Liquid layer below the medium (docs/medium-model.md, "Liquid layer"). Absent = none.
    if (j.contains("liquidLayer")) {
        const json& m = j.at("liquidLayer");
        auto& l = s.liquidLayer;
        l.enabled = m.value("enabled", true);
        l.depthM = m.value("depthM", l.depthM);
        Liquid lq = Liquid::Water;
        const std::string lid = m.value("liquid", std::string("water"));
        if (!liquid::fromId(lid, lq)) throw std::runtime_error("liquidLayer.liquid: unknown liquid '" + lid + "'");
        l.liquid = MediumState::ofLiquid(lq);
        l.liquid.temperatureC = m.value("temperatureC", l.liquid.temperatureC);
        l.liquid.salinityPsu = m.value("salinityPsu", l.liquid.salinityPsu);
        l.liquid.pH = m.value("pH", l.liquid.pH);
        if (!(l.depthM > 0.0)) throw std::runtime_error("liquidLayer.depthM must be > 0");
    }

    // CREATIVE mode (docs/adr/0007-creative-mode.md). Absent = PHYSICAL.
    if (j.contains("creative")) {
        const json& m = j.at("creative");
        auto& c = s.creative;
        c.enabled = m.value("enabled", true);
        c.roomScale = m.value("roomScale", c.roomScale);
        c.decayStretch = m.value("decayStretch", c.decayStretch);
        c.absorptionScale = m.value("absorptionScale", c.absorptionScale);
        c.absorptionTilt = m.value("absorptionTilt", c.absorptionTilt);
        c.reflectionDensity = m.value("reflectionDensity", c.reflectionDensity);
        c.speedOfSoundScale = m.value("speedOfSoundScale", c.speedOfSoundScale);
        c.mediumAbsorptionScale = m.value("mediumAbsorptionScale", c.mediumAbsorptionScale);
        c.irStretch = m.value("irStretch", c.irStretch);
        c.freeze = m.value("freeze", c.freeze);
        c.freezeTimeS = m.value("freezeTimeS", c.freezeTimeS);
        if (c.roomScale <= 0 || c.decayStretch <= 0 || c.reflectionDensity <= 0 || c.speedOfSoundScale <= 0 || c.irStretch <= 0)
            throw std::runtime_error("creative: scales must be positive");
        if (c.absorptionScale < 0 || c.mediumAbsorptionScale < 0) throw std::runtime_error("creative: absorption scales must be >= 0");
    }
    return s;
}

std::string sceneToJson(const SceneDesc& s) {
    json j;
    j["name"] = s.name;
    j["sampleRate"] = s.sampleRate;
    j["room"] = {{"type", geometry::toString(s.shape.kind)}, {"dimensions", writeVec3(s.room.size)}};
    if (s.shape.kind != geometry::ShapeKind::Box)
        j["room"]["shape"] = {{"cornerRadiusM", s.shape.cornerRadiusM}, {"splayDeg", s.shape.splayDeg},
                              {"ceilingTiltDeg", s.shape.ceilingTiltDeg}, {"vaultFraction", s.shape.vaultFraction},
                              {"curvature", s.shape.curvature}};
    json surf;
    for (int k = 0; k < 6; ++k) {
        if (const auto& def = s.materials[k]) {
            const auto* builtin = materials::MaterialLibrary::builtin().find(def->id);
            if (builtin && !def->userDefined) surf[ShoeboxRoom::kSurfaceNames[k]] = {{"material", def->id}};
            else surf[ShoeboxRoom::kSurfaceNames[k]] = {{"material", json::parse(materials::materialToJson(*def))}};
            continue;
        }
        surf[ShoeboxRoom::kSurfaceNames[k]] = {{"name", s.room.surfaces[k].name},
                                               {"absorption", writeBands(s.room.surfaces[k].absorption)},
                                               {"scattering", writeBands(s.room.surfaces[k].scattering)}};
    }
    j["surfaces"] = surf;
    j["medium"] = {{"type", toString(s.medium.type)}, {"temperatureC", s.medium.temperatureC},
                   {"pressureKPa", s.medium.pressurePa / 1000.0}, {"humidityPercent", s.medium.relativeHumidityPercent}};
    if (s.medium.type == MediumType::Liquid) {
        j["medium"]["liquid"] = liquid::id(s.medium.liquid);
        j["medium"]["freeSurface"] = s.medium.freeSurface;
        if (s.medium.liquid == Liquid::SeaWater) { j["medium"]["salinityPsu"] = s.medium.salinityPsu; j["medium"]["pH"] = s.medium.pH; }
    }
    if (s.medium.type == MediumType::Mixture) {
        json comp = json::object();
        for (const auto& c : s.medium.composition) comp[gas::id(c.gas)] = c.fraction;
        j["medium"]["composition"] = comp;
    }
    j["source"] = {{"position", writeVec3(s.source.position)}};
    json rec = json::array();
    for (const auto& r : s.receivers) rec.push_back({{"name", r.name}, {"position", writeVec3(r.position)}});
    j["receivers"] = rec;
    const auto& sim = s.simulation;
    j["simulation"] = {{"imageSourceOrder", sim.imageSourceOrder}, {"rays", sim.rayCount}, {"maxTimeS", sim.maxTimeS},
                       {"receiverRadiusM", sim.receiverRadiusM}, {"histogramBinS", sim.histogramBinS},
                       {"seed", sim.seed}, {"threads", sim.threads},
                       {"waveModel", sim.waveModel}, {"crossoverHz", sim.crossoverHz}};
    if (s.liquidLayer.enabled) {
        const auto& l = s.liquidLayer;
        j["liquidLayer"] = {{"enabled", true}, {"depthM", l.depthM}, {"liquid", liquid::id(l.liquid.liquid)},
                            {"temperatureC", l.liquid.temperatureC}, {"salinityPsu", l.liquid.salinityPsu}, {"pH", l.liquid.pH}};
    }
    if (s.creative.enabled) {
        const auto& c = s.creative;
        j["creative"] = {{"enabled", true}, {"roomScale", c.roomScale}, {"decayStretch", c.decayStretch},
                         {"absorptionScale", c.absorptionScale}, {"absorptionTilt", c.absorptionTilt},
                         {"reflectionDensity", c.reflectionDensity}, {"speedOfSoundScale", c.speedOfSoundScale},
                         {"mediumAbsorptionScale", c.mediumAbsorptionScale}, {"irStretch", c.irStretch},
                         {"freeze", c.freeze}, {"freezeTimeS", c.freezeTimeS}};
    }
    return j.dump(2);
}

} // namespace space
