add_library(space_physics STATIC src/Air.cpp src/Gas.cpp src/Medium.cpp src/Liquid.cpp)
target_include_directories(space_physics PUBLIC include)
target_link_libraries(space_physics PUBLIC space::core)
add_library(space::physics ALIAS space_physics)
