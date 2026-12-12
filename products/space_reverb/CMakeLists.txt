# SPACE REVERB plugin (stage 2b): VST3 + Standalone with JUCE's generic editor.
include(FetchContent)
set(SPACE_JUCE_DIR "" CACHE PATH "Local JUCE checkout (optional; otherwise JUCE 9.0.7 is fetched with git)")
if(SPACE_JUCE_DIR)
  add_subdirectory(${SPACE_JUCE_DIR} ${CMAKE_BINARY_DIR}/juce)
else()
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

juce_add_plugin(SpaceReverb
  COMPANY_NAME "SPACE"
  PRODUCT_NAME "SPACE REVERB"
  BUNDLE_ID "audio.space.reverb"
  PLUGIN_MANUFACTURER_CODE Spce
  PLUGIN_CODE SpRv
  FORMATS VST3 Standalone
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Fx Reverb)

target_sources(SpaceReverb PRIVATE
  Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/SceneParameters.cpp Source/SimulationWorker.cpp)

target_compile_definitions(SpaceReverb PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(SpaceReverb
  PUBLIC space::acoustics space::render juce::juce_audio_utils
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Headless smoke test of the processor (links the plugin's shared code).
juce_add_console_app(SpaceReverbSmokeTest PRODUCT_NAME "SpaceReverbSmokeTest")
target_sources(SpaceReverbSmokeTest PRIVATE Tests/PluginSmokeTest.cpp)
target_compile_definitions(SpaceReverbSmokeTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(SpaceReverbSmokeTest PRIVATE SpaceReverb juce::juce_recommended_config_flags)
