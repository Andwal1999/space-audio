add_library(space_acoustics STATIC
  src/SceneJson.cpp src/ImageSource.cpp src/MeshImageSource.cpp src/RayTracer.cpp src/LateSynthesis.cpp
  src/Modes.cpp src/ModalModel.cpp src/Analysis.cpp src/Simulator.cpp src/Creative.cpp src/LiquidLayer.cpp)
target_include_directories(space_acoustics PUBLIC include)
target_link_libraries(space_acoustics PUBLIC space::physics space::materials space::geometry PRIVATE nlohmann_json::nlohmann_json)
find_package(Threads REQUIRED)
target_link_libraries(space_acoustics PRIVATE Threads::Threads)
add_library(space::acoustics ALIAS space_acoustics)
