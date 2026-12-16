# Liquid Wave Generator: wave surface + real-time modulation stages (no JUCE, real-time safe).
add_library(space_modulation STATIC src/WaveField.cpp src/WaveModulator.cpp)
target_include_directories(space_modulation PUBLIC include)
add_library(space::modulation ALIAS space_modulation)
