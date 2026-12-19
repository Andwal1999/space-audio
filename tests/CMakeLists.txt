add_executable(space_tests
  test_core.cpp test_air.cpp test_gases.cpp test_image_source.cpp test_raytracer.cpp test_simulation.cpp test_convolver.cpp test_materials.cpp test_modal.cpp test_geometry.cpp test_creative.cpp test_liquids.cpp test_parametric_eq.cpp test_audit.cpp test_liquid_layer.cpp)
target_link_libraries(space_tests PRIVATE space::acoustics space::render catch2_amalgamated)
add_test(NAME space_tests COMMAND space_tests)
add_subdirectory(quality)

# Liquid Wave Generator (wave surface + modulated reverb stages).
add_executable(space_wave_tests test_wave.cpp)
target_link_libraries(space_wave_tests PRIVATE space::modulation catch2_amalgamated)
add_test(NAME space_wave_tests COMMAND space_wave_tests)
