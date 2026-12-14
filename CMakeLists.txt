cmake_minimum_required(VERSION 3.22)

# Static runtime on Windows: no Visual C++ redistributable needed on your machine
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# Universal binary on macOS (Apple Silicon + Intel)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

project(GuitarPitchShifter VERSION 1.0.0)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(GuitarPitchShifter
    COMPANY_NAME "HomeStudio"
    PLUGIN_MANUFACTURER_CODE Hsmo
    PLUGIN_CODE Gps1
    FORMATS VST3
    PRODUCT_NAME "Guitar Pitch Shifter"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(GuitarPitchShifter PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PitchShifter.h)

target_compile_definitions(GuitarPitchShifter PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(GuitarPitchShifter
    PRIVATE juce::juce_audio_utils
    PUBLIC  juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
