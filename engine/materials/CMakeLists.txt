set(SPACE_MATERIALS_JSON ${CMAKE_SOURCE_DIR}/data/materials/builtin.json)
set(SPACE_MATERIALS_CPP ${CMAKE_CURRENT_BINARY_DIR}/BuiltinMaterials.cpp)
add_custom_command(OUTPUT ${SPACE_MATERIALS_CPP}
  COMMAND ${CMAKE_COMMAND} -DINPUT=${SPACE_MATERIALS_JSON} -DOUTPUT=${SPACE_MATERIALS_CPP} -P ${CMAKE_CURRENT_SOURCE_DIR}/EmbedFile.cmake
  DEPENDS ${SPACE_MATERIALS_JSON} ${CMAKE_CURRENT_SOURCE_DIR}/EmbedFile.cmake
  COMMENT "Embedding the built-in material library")

add_library(space_materials STATIC
  src/MaterialModels.cpp src/MaterialLibrary.cpp src/Resolve.cpp ${SPACE_MATERIALS_CPP})
target_include_directories(space_materials PUBLIC include)
target_link_libraries(space_materials PUBLIC space::physics PRIVATE nlohmann_json::nlohmann_json)
add_library(space::materials ALIAS space_materials)
