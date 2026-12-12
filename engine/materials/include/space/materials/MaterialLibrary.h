#pragma once
#include "space/materials/Material.h"
#include <optional>
#include <string>
#include <vector>

namespace space::materials {

/** Parse one material from its JSON object text. Throws std::runtime_error with a readable message. */
MaterialDefinition materialFromJson(const std::string& jsonObjectText);
/** Serialise one material to a JSON object (pretty-printed). */
std::string materialToJson(const MaterialDefinition& m);

/**
 * A set of materials: the built-in library (data/materials/builtin.json, compiled into the binary)
 * plus user materials, which can be saved to and loaded from JSON files.
 */
class MaterialLibrary {
public:
    /** The built-in library. Thread-safe, parsed once. */
    static const MaterialLibrary& builtin();

    /** Parse a library file ({"materials": [...]}). Throws std::runtime_error on errors. */
    static MaterialLibrary fromJson(const std::string& text, bool userDefined);
    std::string toJson() const;

    const std::vector<MaterialDefinition>& all() const { return materials_; }
    const MaterialDefinition* find(const std::string& id) const;
    int indexOf(const std::string& id) const;

    /** Add or replace (same id) a material. Ids must be non-empty ASCII without spaces. */
    void add(MaterialDefinition m);
    bool remove(const std::string& id);

private:
    std::vector<MaterialDefinition> materials_;
};

/** Raw text of the built-in library file (embedded at build time). */
const std::string& builtinLibraryJson();

} // namespace space::materials
