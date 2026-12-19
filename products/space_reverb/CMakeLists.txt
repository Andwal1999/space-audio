# SPACE REVERB plugin: VST3 + Standalone with its own editor (3D room view, Polish UI texts).
include(FetchContent)
set(SPACE_JUCE_DIR "" CACHE PATH "Local JUCE checkout (optional; otherwise JUCE 9.0.7 is fetched with git)")
if(SPACE_JUCE_DIR)
  add_subdirectory(${SPACE_JUCE_DIR} ${CMAKE_BINARY_DIR}/juce)
else()
  FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(juce)
endif()

# macOS: Audio Unit as well (Logic, GarageBand, MainStage). Universal binary arm64 + x86_64 comes from
# CMAKE_OSX_ARCHITECTURES (preset macos-universal).
set(SPACE_PLUGIN_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND SPACE_PLUGIN_FORMATS AU)
endif()

juce_add_plugin(SpaceReverb
  COMPANY_NAME "SPACE"
  PRODUCT_NAME "SPACE REVERB"
  BUNDLE_ID "audio.space.reverb"
  PLUGIN_MANUFACTURER_CODE Spce
  PLUGIN_CODE SpRv
  FORMATS ${SPACE_PLUGIN_FORMATS}
  AU_MAIN_TYPE kAudioUnitType_Effect
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "SPACE REVERB przetwarza dźwięk z wejścia audio (mikrofon, karta dźwiękowa)."
  IS_SYNTH FALSE
  NEEDS_MIDI_INPUT FALSE
  NEEDS_MIDI_OUTPUT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Fx Reverb)

target_sources(SpaceReverb PRIVATE
  Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/SceneParameters.cpp Source/SimulationWorker.cpp
  Source/VisualSnapshot.cpp Source/Presets.cpp
  Source/ui/Strings.cpp Source/ui/Theme.cpp Source/ui/RoomView3D.cpp Source/ui/ResponseView.cpp Source/ui/ControlPanel.cpp Source/ui/PresetBar.cpp
  Source/wave/WaveParameters.cpp Source/ui/WaveView.cpp Source/ui/WavePage.cpp
  Source/eq/EqParameters.cpp Source/ui/EqView.cpp)

# Built-in preset libraries (data/presets/builtin.json: spaces, instrumenty.json: instruments) embedded in the binary.
juce_add_binary_data(SpaceReverbPresetData HEADER_NAME BinaryData.h NAMESPACE BinaryData
  SOURCES ${PROJECT_SOURCE_DIR}/data/presets/builtin.json ${PROJECT_SOURCE_DIR}/data/presets/instrumenty.json)
set_target_properties(SpaceReverbPresetData PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_compile_definitions(SpaceReverb PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
# Linux Standalone: JACK as well as ALSA (PipeWire provides both). JUCE loads libjack at run time,
# so JACK is optional for users; building with it needs the JACK headers (libjack-jackd2-dev).
# Without the headers the build still works, ALSA only (release packages must have JACK).
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_path(SPACE_JACK_INCLUDE_DIR jack/jack.h)
  if(SPACE_JACK_INCLUDE_DIR)
    target_compile_definitions(SpaceReverb PUBLIC JUCE_JACK=1)
  else()
    message(WARNING "jack/jack.h not found (libjack-jackd2-dev): Standalone will support ALSA only")
  endif()
endif()

target_link_libraries(SpaceReverb
  PUBLIC space::acoustics space::render space::modulation juce::juce_audio_utils juce::juce_dsp SpaceReverbPresetData
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Headless smoke test of the processor (links the plugin's shared code).
juce_add_console_app(SpaceReverbSmokeTest PRODUCT_NAME "SpaceReverbSmokeTest")
target_sources(SpaceReverbSmokeTest PRIVATE Tests/PluginSmokeTest.cpp)
target_compile_definitions(SpaceReverbSmokeTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(SpaceReverbSmokeTest PRIVATE SpaceReverb juce::juce_recommended_config_flags)

# Renders the editor to PNG (BASIC / ADVANCED / vacuum) for visual review in CI and locally.
juce_add_console_app(SpaceReverbEditorSnapshot PRODUCT_NAME "SpaceReverbEditorSnapshot")
target_sources(SpaceReverbEditorSnapshot PRIVATE Tests/EditorSnapshot.cpp)
target_compile_definitions(SpaceReverbEditorSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(SpaceReverbEditorSnapshot PRIVATE SpaceReverb juce::juce_recommended_config_flags)

# Quality and performance test of the processor (stage 10): latency, state, clicks, real-time
# safety, CPU for 44.1-192 kHz / buffers 32-2048, soak, listening files. See docs/testing.md.
juce_add_console_app(SpaceReverbQualityTest PRODUCT_NAME "SpaceReverbQualityTest")
target_sources(SpaceReverbQualityTest PRIVATE Tests/PluginQualityTest.cpp)
target_compile_definitions(SpaceReverbQualityTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(SpaceReverbQualityTest PRIVATE SpaceReverb juce::juce_audio_formats juce::juce_recommended_config_flags ${CMAKE_DL_LIBS})

# Checks the preset library through the plugin parameters (--check) and renders presets for listening (--out DIR).
juce_add_console_app(SpaceReverbPresetRender PRODUCT_NAME "SpaceReverbPresetRender")
target_sources(SpaceReverbPresetRender PRIVATE Tests/PresetRender.cpp)
target_compile_definitions(SpaceReverbPresetRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(SpaceReverbPresetRender PRIVATE SpaceReverb juce::juce_recommended_config_flags)

# Liquid Wave Generator: off = bit-exact, every wave type and target, clicks, Bypass / Dry / Wet,
# real-time safety, CPU, long run; --render DIR writes listening files.
juce_add_console_app(SpaceReverbWaveTest PRODUCT_NAME "SpaceReverbWaveTest")
target_sources(SpaceReverbWaveTest PRIVATE Tests/WaveTest.cpp)
target_compile_definitions(SpaceReverbWaveTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(SpaceReverbWaveTest PRIVATE SpaceReverb juce::juce_audio_formats juce::juce_recommended_config_flags ${CMAKE_DL_LIBS})
# Input and reverb equalizers in the real processor: transparency, response, clicks, bypass,
# analyser taps, real-time safety, CPU, long run. Usage: SpaceReverbEqTest [--quick | --full]
juce_add_console_app(SpaceReverbEqTest PRODUCT_NAME "SpaceReverbEqTest")
target_sources(SpaceReverbEqTest PRIVATE Tests/PluginEqTest.cpp)
target_compile_definitions(SpaceReverbEqTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(SpaceReverbEqTest PRIVATE SpaceReverb juce::juce_recommended_config_flags ${CMAKE_DL_LIBS})
# Preset switching in real time: time to the first and the full-quality response, callbacks, clicks, level
# jumps (audit 2026-12). Usage: SpaceReverbPresetSwitchBench [--fs 48000] [--block 256] [--csv FILE]
juce_add_console_app(SpaceReverbPresetSwitchBench PRODUCT_NAME "SpaceReverbPresetSwitchBench")
target_sources(SpaceReverbPresetSwitchBench PRIVATE Tests/PresetSwitchBench.cpp)
target_compile_definitions(SpaceReverbPresetSwitchBench PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(SpaceReverbPresetSwitchBench PRIVATE SpaceReverb juce::juce_dsp juce::juce_recommended_config_flags)
# Liquid Wave Generator audit (point 6E): generator OFF vs ON on identical input, every type, frequency,
# amplitude; RMS / sample difference, correlation, spectrum, IR over time. Usage: SpaceReverbWaveAudit [--csv FILE]
juce_add_console_app(SpaceReverbWaveAudit PRODUCT_NAME "SpaceReverbWaveAudit")
target_sources(SpaceReverbWaveAudit PRIVATE Tests/WaveAudit.cpp)
target_compile_definitions(SpaceReverbWaveAudit PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(SpaceReverbWaveAudit PRIVATE SpaceReverb juce::juce_dsp juce::juce_audio_formats juce::juce_recommended_config_flags)
