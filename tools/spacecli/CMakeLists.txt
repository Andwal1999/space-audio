add_executable(spacecli main.cpp Report.cpp Materials.cpp)
target_link_libraries(spacecli PRIVATE space::acoustics nlohmann_json::nlohmann_json)
