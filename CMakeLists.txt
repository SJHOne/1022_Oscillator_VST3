cmake_minimum_required(VERSION 3.22)
project(Oscillator1022 VERSION 0.2.3 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Built in, so that the plugins load on a computer without the Microsoft runtime package.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
enable_testing()

option(BFO_BUILD_PLUGIN "Build the JUCE plugins and host test" ON)

# The oscillator: plain C++, no JUCE.
add_library(bfo_dsp INTERFACE)
target_include_directories(bfo_dsp INTERFACE dsp)

add_executable(dsp_tests tests/dsp_tests.cpp)
target_link_libraries(dsp_tests PRIVATE bfo_dsp)
add_test(NAME dsp COMMAND dsp_tests)

if(BFO_BUILD_PLUGIN)
  include(FetchContent)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 9.0.7
    GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)

  # Rendered artwork, made by art/render.py and art/pack.py.
  file(GLOB BFO_IMAGES CONFIGURE_DEPENDS art/images/*)
  juce_add_binary_data(artwork HEADER_NAME ArtData.h NAMESPACE artdata SOURCES ${BFO_IMAGES})

  # One source, two plugins: an instrument, and an effect whose track drives Ext. Mod. and the compressor.
  # The codes identify the plugins inside saved songs. Never change them.
  function(bfo_add_plugin target name code synth categories)
    juce_add_plugin(${target}
      PRODUCT_NAME "${name}"
      COMPANY_NAME "Radiophonic Instruments"     # shared by all of them, so that hosts can list them together
      BUNDLE_ID "local.oscillator1022.${target}"
      PLUGIN_MANUFACTURER_CODE Hbfo
      PLUGIN_CODE ${code}
      FORMATS VST3
      VST3_CATEGORIES ${categories}
      IS_SYNTH ${synth}
      NEEDS_MIDI_INPUT TRUE
      COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(${target} PRIVATE plugin/Processor.cpp plugin/Editor.cpp)
    target_compile_definitions(${target} PUBLIC
      JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(${target}
      PRIVATE bfo_dsp artwork juce::juce_audio_utils
      PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
  endfunction()
  bfo_add_plugin(Osc1022 "1022 Oscillator" Osc1 TRUE Instrument Synth)
  bfo_add_plugin(Osc1022FX "1022 Oscillator FX" Osc2 FALSE Fx Generator)

  # Loads the built VST3s as a DAW would.
  juce_add_console_app(host_test PRODUCT_NAME "host_test")
  target_sources(host_test PRIVATE tests/host_test.cpp)
  target_compile_definitions(host_test PRIVATE
    JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(host_test PRIVATE juce::juce_audio_processors
    juce::juce_recommended_config_flags)
  add_dependencies(host_test Osc1022_VST3 Osc1022FX_VST3)
  get_target_property(osc_vst3 Osc1022_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
  get_target_property(osc_fx_vst3 Osc1022FX_VST3 JUCE_PLUGIN_ARTEFACT_FILE)
  add_test(NAME host_instrument COMMAND host_test "${osc_vst3}" instrument)
  add_test(NAME host_effect COMMAND host_test "${osc_fx_vst3}" effect)

  juce_add_console_app(midi_test PRODUCT_NAME "midi_test")
  target_sources(midi_test PRIVATE tests/midi_test.cpp)
  target_compile_definitions(midi_test PRIVATE
    JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(midi_test PRIVATE juce::juce_audio_processors
    juce::juce_recommended_config_flags)

  add_dependencies(midi_test Osc1022_VST3 Osc1022FX_VST3)
  add_test(NAME midi_instrument COMMAND midi_test "${osc_vst3}" instrument)
  add_test(NAME midi_effect COMMAND midi_test "${osc_fx_vst3}" effect)

  juce_add_console_app(ui_snapshot PRODUCT_NAME "ui_snapshot")
  target_sources(ui_snapshot PRIVATE tests/ui_snapshot.cpp)
  target_link_libraries(ui_snapshot PRIVATE Osc1022 bfo_dsp juce::juce_audio_utils)
  add_test(NAME window COMMAND ui_snapshot)
endif()
