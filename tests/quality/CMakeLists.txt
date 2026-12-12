# Quality suite (stage 10): physics vs analytic solutions, signal quality, convolver, real-time safety.
# Runs with ctest on Linux and Windows. Measured values go to $SPACE_QUALITY_METRICS when set
# (tools/quality/make_report.py turns them into docs/reports/quality.md).
add_executable(space_quality_tests q_physics.cpp q_signal.cpp q_convolver.cpp)
target_link_libraries(space_quality_tests PRIVATE space::acoustics space::render catch2_amalgamated)
target_compile_definitions(space_quality_tests PRIVATE SPACE_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
add_test(NAME space_quality_tests COMMAND space_quality_tests)
set_tests_properties(space_quality_tests PROPERTIES LABELS quality TIMEOUT 1800)

add_executable(space_rt_tests q_realtime.cpp)
target_link_libraries(space_rt_tests PRIVATE space::render catch2_amalgamated)
add_test(NAME space_rt_tests COMMAND space_rt_tests)
set_tests_properties(space_rt_tests PROPERTIES LABELS quality)
