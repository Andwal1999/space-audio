add_library(space_core STATIC src/FFT.cpp src/Wav.cpp src/BandFilterBank.cpp)
target_include_directories(space_core PUBLIC include)
add_library(space::core ALIAS space_core)
