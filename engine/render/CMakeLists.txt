add_library(space_render STATIC src/FFTPlan.cpp src/Convolver.cpp src/ParametricEq.cpp)
target_include_directories(space_render PUBLIC include)
target_link_libraries(space_render PUBLIC space::core)
add_library(space::render ALIAS space_render)
