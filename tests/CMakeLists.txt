add_executable(space_tests
  test_core.cpp test_air.cpp test_image_source.cpp test_raytracer.cpp test_simulation.cpp)
target_link_libraries(space_tests PRIVATE space::acoustics catch2_amalgamated)
add_test(NAME space_tests COMMAND space_tests)
