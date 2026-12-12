#include "space/materials/MaterialLibrary.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace space::materials {

using nlohmann::json;

std::string_view toString(DataOrigin o) {
    switch (o) {
        case DataOrigin::Literature:   return "literature";
        case DataOrigin::Extrapolated: return "extrapolated";
        case DataOrigin::Model:        return "model";
        case DataOrigin::Estimate:     return "estimate";
    }
    return "unknown";
}

namespace {

DataOrigin originFromString(const std::string& s) {
    if (s == "literature") return DataOrigin::Literature;
    if (s == "extrapolated") return DataOrigin::Extrapolated;
    if (s == "model") return DataOrigin::Model;
    if (s == "estimate") return DataOrigin::Estimate;
    throw std::runtime_error("unknown data origin '" + s + "'");
}

std::size_t bandIndexForNominal(double hz) {
    for (std::size_t b = 0; b < kNumBands; ++b)
        if (std::abs(bandCentreHz(b) - hz) / bandCentreHz(b) < 0.1) return b;
    throw std::runtime_error("from_hz must be an octave band centre (63, 125, ..., 16000)");
}

// Values starting at band 'first'; bands outside are copied from the nearest given band (extrapolated).
void readBandTable(const json& j, const std::string& what, bool userDefined, BandArray& values,
                   std::array<DataOrigin, kNumBands>& origin) {
    const auto& v = j.at("values");
    if (!v.is_array() || v.empty()) throw std::runtime_error(what + ".values: expected a non-empty array");
    const std::size_t first = bandIndexForNominal(j.value("from_hz", 63.0));
    if (first + v.size() > kNumBands) throw std::runtime_error(what + ".values: too many bands");
    DataOrigin given = userDefined ? DataOrigin::Estimate : DataOrigin::Literature;
    if (j.value("estimate", false)) given = DataOrigin::Estimate;
    for (std::size_t i = 0; i < v.size(); ++i) {
        const double x = v[i].get<double>();
        if (!(x >= 0.0 && x <= 1.0)) throw std::runtime_error(what + ".values: coefficients must be within 0..1");
        values[first + i] = x;
        origin[first + i] = given;
    }
    const std::size_t last = first + v.size() - 1;
    for (std::size_t b = 0; b < first; ++b) { values[b] = values[first]; origin[b] = DataOrigin::Extrapolated; }
    for (std::size_t b = last + 1; b < kNumBands; ++b) { values[b] = values[last]; origin[b] = DataOrigin::Extrapolated; }
    if (j.contains("origins")) {
        const auto& o = j.at("origins");
        if (!o.is_array() || o.size() != kNumBands) throw std::runtime_error(what + ".origins: expected 9 entries");
        for (std::size_t b = 0; b < kNumBands; ++b) origin[b] = originFromString(o[b].get<std::string>());
    }
}

json writeBandTable(const BandArray& values, const std::array<DataOrigin, kNumBands>& origin) {
    json o = json::array();
    for (auto x : origin) o.push_back(std::string(toString(x)));
    return {{"from_hz", 63}, {"values", std::vector<double>(values.begin(), values.end())}, {"origins", o}};
}

bool validId(const std::string& id) {
    return !id.empty() && std::all_of(id.begin(), id.end(), [](unsigned char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '.';
    });
}

MaterialDefinition parse(const json& j, bool userDefined) {
    MaterialDefinition m;
    m.id = j.at("id").get<std::string>();
    if (!validId(m.id)) throw std::runtime_error("material id '" + m.id + "': use letters, digits, '_', '-', '.' only");
    const std::string w = "material '" + m.id + "'";
    m.userDefined = j.value("user_defined", userDefined);
    m.category = j.value("category", "");
    m.namePl = j.value("name_pl", m.id);
    m.nameEn = j.value("name_en", m.namePl);
    m.descriptionPl = j.value("description_pl", "");

    const json& a = j.at("absorption");
    m.absorptionSource = a.value("source", "");
    if (a.value("model", "table") == "layers") {
        m.absorption.kind = AbsorptionSpec::Kind::Layers;
        for (const auto& l : a.at("layers")) {
            Layer layer;
            const std::string type = l.at("type").get<std::string>();
            if (type == "porous") {
                layer.type = Layer::Type::Porous;
                layer.flowResistivity = l.at("flow_resistivity_pa_s_m2").get<double>();
                if (!(layer.flowResistivity >= 100.0 && layer.flowResistivity <= 1e7))
                    throw std::runtime_error(w + ": flow resistivity must be 100..1e7 Pa s/m^2");
            } else if (type == "gas") {
                layer.type = Layer::Type::Gas;
            } else throw std::runtime_error(w + ": layer type must be 'porous' or 'gas'");
            layer.thicknessM = l.at("thickness_m").get<double>();
            if (!(layer.thicknessM >= 0.0 && layer.thicknessM <= 2.0)) throw std::runtime_error(w + ": layer thickness must be 0..2 m");
            m.absorption.layers.push_back(layer);
        }
        if (m.absorption.layers.empty()) throw std::runtime_error(w + ": a layered material needs at least one layer");
        m.absorption.tableOrigin.fill(DataOrigin::Model);
    } else {
        m.absorption.kind = AbsorptionSpec::Kind::Table;
        readBandTable(a, w + ".absorption", m.userDefined, m.absorption.table, m.absorption.tableOrigin);
    }

    const json& s = j.at("scattering");
    m.scatteringSource = s.value("source", "");
    if (s.contains("values")) {
        m.scattering.kind = ScatteringSpec::Kind::Table;
        readBandTable(s, w + ".scattering", m.userDefined, m.scattering.table, m.scattering.tableOrigin);
    } else {
        m.scattering.kind = ScatteringSpec::Kind::Roughness;
        m.scattering.rmsRoughnessM = s.at("rms_roughness_m").get<double>();
        m.scattering.minimum = s.value("minimum", 0.05);
        if (!(m.scattering.rmsRoughnessM >= 0.0 && m.scattering.rmsRoughnessM <= 1.0)) throw std::runtime_error(w + ": rms_roughness_m must be 0..1 m");
        if (!(m.scattering.minimum >= 0.0 && m.scattering.minimum < 1.0)) throw std::runtime_error(w + ": scattering minimum must be 0..1");
        m.scattering.tableOrigin.fill(DataOrigin::Estimate);
        if (m.scatteringSource.empty())
            m.scatteringSource = "Szacunek: chropowatość powierzchni + model Kirchhoffa/Beckmanna (Beckmann & Spizzichino 1963), minimum 0,05";
    }
    return m;
}

json write(const MaterialDefinition& m) {
    json j{{"id", m.id}, {"category", m.category}, {"name_pl", m.namePl}, {"name_en", m.nameEn},
           {"description_pl", m.descriptionPl}, {"user_defined", m.userDefined}};
    if (m.absorption.kind == AbsorptionSpec::Kind::Layers) {
        json layers = json::array();
        for (const auto& l : m.absorption.layers) {
            if (l.type == Layer::Type::Porous)
                layers.push_back({{"type", "porous"}, {"thickness_m", l.thicknessM}, {"flow_resistivity_pa_s_m2", l.flowResistivity}});
            else layers.push_back({{"type", "gas"}, {"thickness_m", l.thicknessM}});
        }
        j["absorption"] = {{"model", "layers"}, {"layers", layers}};
    } else {
        j["absorption"] = writeBandTable(m.absorption.table, m.absorption.tableOrigin);
    }
    j["absorption"]["source"] = m.absorptionSource;
    if (m.scattering.kind == ScatteringSpec::Kind::Table) j["scattering"] = writeBandTable(m.scattering.table, m.scattering.tableOrigin);
    else j["scattering"] = {{"rms_roughness_m", m.scattering.rmsRoughnessM}, {"minimum", m.scattering.minimum}};
    j["scattering"]["source"] = m.scatteringSource;
    return j;
}

json parseText(const std::string& text) {
    try { return json::parse(text); }
    catch (const std::exception& e) { throw std::runtime_error(std::string("JSON parse error: ") + e.what()); }
}

} // namespace

MaterialDefinition materialFromJson(const std::string& text) { return parse(parseText(text), true); }
std::string materialToJson(const MaterialDefinition& m) { return write(m).dump(2); }

const MaterialLibrary& MaterialLibrary::builtin() {
    static const MaterialLibrary lib = fromJson(builtinLibraryJson(), false);
    return lib;
}

MaterialLibrary MaterialLibrary::fromJson(const std::string& text, bool userDefined) {
    const json j = parseText(text);
    MaterialLibrary lib;
    for (const auto& m : j.at("materials")) lib.add(parse(m, userDefined));
    return lib;
}

std::string MaterialLibrary::toJson() const {
    json arr = json::array();
    for (const auto& m : materials_) arr.push_back(write(m));
    return json{{"format", "space-materials"}, {"version", 1}, {"materials", arr}}.dump(1);
}

const MaterialDefinition* MaterialLibrary::find(const std::string& id) const {
    const int i = indexOf(id);
    return i < 0 ? nullptr : &materials_[static_cast<std::size_t>(i)];
}

int MaterialLibrary::indexOf(const std::string& id) const {
    for (std::size_t i = 0; i < materials_.size(); ++i) if (materials_[i].id == id) return static_cast<int>(i);
    return -1;
}

void MaterialLibrary::add(MaterialDefinition m) {
    if (!validId(m.id)) throw std::runtime_error("invalid material id '" + m.id + "'");
    const int i = indexOf(m.id);
    if (i >= 0) materials_[static_cast<std::size_t>(i)] = std::move(m);
    else materials_.push_back(std::move(m));
}

bool MaterialLibrary::remove(const std::string& id) {
    const int i = indexOf(id);
    if (i < 0) return false;
    materials_.erase(materials_.begin() + i);
    return true;
}

} // namespace space::materials
