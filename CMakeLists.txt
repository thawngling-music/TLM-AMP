cmake_minimum_required(VERSION 3.22)

# Must be set before project() so the plugin is a universal binary (Apple Silicon + Intel)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures")
endif()

project(TLMAmp VERSION 0.3.0)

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
    GIT_TAG main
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

target_sources(TLMAmp PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(TLMAmp PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TLMAmp
    PRIVATE
        NAMCoreLib
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
