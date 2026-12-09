cmake_minimum_required(VERSION 3.22)

# Must be set before project() so the plugin is a universal binary (Apple Silicon + Intel)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures")
endif()

project(TLMAmp VERSION 0.16.3)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)

# Neural Amp Modeler core (loads .nam files). We only need its sources, not its own CMake project,
# so SOURCE_SUBDIR points to a folder that has no CMakeLists.txt.
FetchContent_Declare(NAMCore
    GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
    GIT_TAG v0.5.4
    GIT_SHALLOW ON
    SOURCE_SUBDIR tlm_no_cmake_here)

FetchContent_MakeAvailable(JUCE NAMCore)

file(GLOB_RECURSE NAM_SOURCES CONFIGURE_DEPENDS "${namcore_SOURCE_DIR}/NAM/*.cpp")
add_library(NAMCoreLib STATIC ${NAM_SOURCES})
set_target_properties(NAMCoreLib PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(NAMCoreLib SYSTEM PUBLIC
    "${namcore_SOURCE_DIR}"
    "${namcore_SOURCE_DIR}/Dependencies/eigen"
    "${namcore_SOURCE_DIR}/Dependencies/nlohmann")
target_compile_features(NAMCoreLib PUBLIC cxx_std_20)
# A2 fast path: with this defined, v0.5.4's WaveNet config parser spots the A2 shape
# (standard = 8 channels, nano = 3) and instantiates the specialised A2FastModel
# instead of the generic WaveNet (see NAM/wavenet/a2_fast.h in the core). A2 models
# also load without it via the generic WaveNet; this is the CPU-efficient path.
target_compile_definitions(NAMCoreLib PUBLIC NAM_ENABLE_A2_FAST=1)
if(NOT MSVC)
    target_compile_options(NAMCoreLib PRIVATE -w)
endif()

if(APPLE)
    set(TLM_FORMATS VST3 AU Standalone)
else()
    set(TLM_FORMATS VST3 Standalone)
endif()

# NOTE: COMPANY_NAME / PLUGIN_CODE / MANUFACTURER_CODE / PRODUCT_NAME are unchanged from v0.1,
# so existing DAW projects keep finding the plugin after you install this update.
juce_add_plugin(TLMAmp
    COMPANY_NAME "TLM"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    PLUGIN_MANUFACTURER_CODE Tlmx
    PLUGIN_CODE Tlma
    FORMATS ${TLM_FORMATS}
    PRODUCT_NAME "TLM AMP"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/TLM_icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/TLM_icon.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "TLM AMP needs access to your audio interface input to process your guitar."
    COPY_PLUGIN_AFTER_BUILD TRUE)

# UI artwork embedded in the binary. v0.9: only Sam's mascot sticker
# (BinaryData::samsticker_png - JUCE strips '-' from file names).
# v0.10: the amp itself is rendered artwork too - one image per voice,
# drawn by AmpBackdrop with the real knobs overlaid on the blank panel.
# v0.16.2: ONE stack artwork per voice - the Fender-style head on its
# matching cab in a single transparent PNG (studio background keyed
# out). File names in the repo are amp-stack-clean.png (Clean) /
# amp-stack-warm.png (Warm) / amp-stack-crimson.png (Crimson). Their
# BinaryData symbols, per JUCE 8.0.4's generator ('.' -> '_',
# '-' dropped, case kept), are ampstackclean_png / ampstackwarm_png /
# ampstackcrimson_png, and AmpBackdrop loads them by those symbols
# directly, like the sticker. (The v0.13-v0.15 amp-*.png / cab-*.png
# files are no longer embedded; they can stay in the repo unused.)
juce_add_binary_data(TLMImages
    HEADER_NAME BinaryData.h
    NAMESPACE BinaryData
    SOURCES
        source/sam-sticker.png
        source/amp-stack-clean.png
        source/amp-stack-warm.png
        source/amp-stack-crimson.png
        source/pedal-gate.png
        source/pedal-drive.png
        source/pedal-comp.png
        source/pedal-chorus.png
        source/pedal-delay.png
        source/pedal-reverb.png)

target_sources(TLMAmp PRIVATE
    source/PluginProcessor.cpp
    source/PluginEditor.cpp)

target_compile_definitions(TLMAmp PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TLMAmp
    PRIVATE
        NAMCoreLib
        TLMImages
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
