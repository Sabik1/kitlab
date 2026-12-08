cmake_minimum_required(VERSION 3.22)
project(KitLab VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
endif()

include(FetchContent)
if(DEFINED ENV{JUCE_DIR_OVERRIDE})
  add_subdirectory($ENV{JUCE_DIR_OVERRIDE} juce_build)
else()
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(KITLAB_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND KITLAB_FORMATS AU)
endif()

juce_add_plugin(KitLab
  COMPANY_NAME "KitLab"
  PLUGIN_MANUFACTURER_CODE Klmf
  PLUGIN_CODE Klab
  FORMATS ${KITLAB_FORMATS}
  PRODUCT_NAME "KitLab"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Instrument Sampler
  AU_MAIN_TYPE kAudioUnitType_MusicDevice
  BUNDLE_ID com.kitlab.kitlab)

target_sources(KitLab PRIVATE
  Source/PluginProcessor.cpp
  Source/PluginEditor.cpp)

target_compile_definitions(KitLab PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(KitLab
  PRIVATE
    juce::juce_audio_utils
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
