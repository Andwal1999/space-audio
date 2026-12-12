# Writes a C++ source that holds the bytes of INPUT as a char array (no string-literal size limits on MSVC).
file(READ "${INPUT}" hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
file(WRITE "${OUTPUT}" "// Generated from ${INPUT}. Do not edit.\n#include <string>\nnamespace space::materials {\nnamespace { const unsigned char kData[] = {${bytes} 0x00}; }\nconst std::string& builtinLibraryJson() {\n    static const std::string s(reinterpret_cast<const char*>(kData), sizeof(kData) - 1);\n    return s;\n}\n}\n")
