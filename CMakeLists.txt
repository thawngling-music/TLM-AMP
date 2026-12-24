cmake_minimum_required(VERSION 3.22)

# Must be set before project() so the plugin is a universal binary (Apple Silicon + Intel)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build architectures")
endif()

project(TLMAmp VERSION 0.17.12)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW ON)

# Neural Amp Modeler core (loads .nam files). We only need its sources, not its own CMake project,
# so SOURCE_SUBDIR points to a folder that has no CMakeLists.txt.
FetchContent_Declare(NAMCore
    GIT_REPOSITORY https://github.com/sdatkinson/NeuralAmpModelerCore.git
    GIT_TAG v0.6.2
    GIT_SHALLOW ON
    SOURCE_SUBDIR tlm_no_cmake_here)

# --- v0.17 open-source DSP libraries (all permissive; see NOTICES.md) ---
# Signalsmith DSP (MIT): FIR oversampling.
FetchContent_Declare(SignalsmithDSP
    URL https://github.com/Signalsmith-Audio/dsp/archive/ca390d28c41ea5108a528e2e81faa4088f2f8ac8.tar.gz
    URL_HASH SHA256=2fbf7ab385d4cfe6d6b381185bcb6cbc055bdabbb9faf5241576b60fce12f0a8
    SOURCE_SUBDIR tlm_no_cmake_here)
# chowdsp_wdf (BSD-3-Clause): wave digital filter circuit modelling.
FetchContent_Declare(ChowdspWdf
    URL https://github.com/Chowdhury-DSP/chowdsp_wdf/archive/3c9265b73f441f79f66cd7f9e3625f56c0e99881.tar.gz
    URL_HASH SHA256=b0260b68df477bbeeb29e3cdb7d7b4cb7de8d2d0cf45be56be22cced417bd26a
    SOURCE_SUBDIR tlm_no_cmake_here)
# FFTConvolver (MIT): partitioned convolution for the cab IR.
FetchContent_Declare(FFTConvolver
    URL https://github.com/HiFi-LoFi/FFTConvolver/archive/f2cdeb04c42141d2caec19ca4f137398b2a76b85.tar.gz
    URL_HASH SHA256=38c7c4d9d2973f80df152993eda871c8ffaf886f9d7185301a890f3f656142a2
    SOURCE_SUBDIR tlm_no_cmake_here)
# RTNeural (BSD-3-Clause): conditioned capture models (.aidax / .json).
# STL backend keeps it dependency-free (no Eigen/xsimd submodules).
FetchContent_Declare(RTNeural
    URL https://github.com/jatinchowdhury18/RTNeural/archive/95c3c0f987a6fe903e7eec71e797405dbed7caf7.tar.gz
    URL_HASH SHA256=a602b67b6c33c4f8e7e703e9aec100c26761af017f66c023a01104eb055947e1)
set(RTNEURAL_STL ON CACHE BOOL "" FORCE)
# cycfi Q (MIT) + infra (MIT): BACF tuner pitch detection, headers only.
FetchContent_Declare(CycfiQ
    URL https://github.com/cycfi/q/archive/b813c798bd0c12e02c7b8f0abe4944fb17cb8458.tar.gz
    URL_HASH SHA256=eb626c8f3ff6793aca0f0c7594ebc0b0928c0993d107715d2695e4b4ac39463e
    SOURCE_SUBDIR tlm_no_cmake_here)
FetchContent_Declare(CycfiInfra
    URL https://github.com/cycfi/infra/archive/31fda36b1cf7729825dc9d78dc3f0b34f4ee4ef0.tar.gz
    URL_HASH SHA256=b8354f017d28190cd071a4758649f6f1302c5678656c789978562781247b7be9
    SOURCE_SUBDIR tlm_no_cmake_here)

FetchContent_MakeAvailable(JUCE NAMCore SignalsmithDSP ChowdspWdf FFTConvolver RTNeural CycfiQ CycfiInfra)

# FFTConvolver has no CMake target we want; build its three sources directly.
add_library(FFTConvolverLib STATIC
    "${fftconvolver_SOURCE_DIR}/FFTConvolver.cpp"
    "${fftconvolver_SOURCE_DIR}/AudioFFT.cpp"
    "${fftconvolver_SOURCE_DIR}/Utilities.cpp")
set_target_properties(FFTConvolverLib PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(FFTConvolverLib SYSTEM PUBLIC "${fftconvolver_SOURCE_DIR}")
target_compile_features(FFTConvolverLib PUBLIC cxx_std_20)
if(NOT MSVC)
    target_compile_options(FFTConvolverLib PRIVATE -w)
endif()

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
    NEEDS_MIDI_INPUT TRUE    # v0.17: MIDI Learn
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
        source/pedal-reverb.png
        source/factory-high-gain.nam
        source/cab-ir-darwin-1x12.wav
        source/cab-ir-darwin-2x12.wav
        source/cab-ir-darwin-4x12.wav
        source/cab-ir-jester-emerald-4x12.wav
        source/cab-ir-jester-brutal-4x12.wav
        source/cab-ir-darwin-1x10-open.wav
        source/cab-ir-darwin-2x10-open.wav
        source/cab-ir-darwin-1x12-open.wav
        source/cab-ir-darwin-2x12-open.wav
        source/cab-ir-british-2x12.wav
        source/cab-ir-british-2x12-air.wav
        source/cab-ir-jester-emerald-4x12-e606.wav
        source/cab-ir-jester-brutal-4x12-blend.wav
        source/cab-ir-jester-brutal-4x12-classic.wav
        source/cab-ir-darwin-1x10-shack.wav
        source/cab-ir-darwin-2x12-slide.wav
        source/cab-ir-jester-emerald-4x12-bright.wav
        source/cab-ir-adventure-cab.wav
        source/cab-ir-vintage-uk-cab.wav)

target_sources(TLMAmp PRIVATE
    source/PluginProcessor.cpp
    source/PluginEditor.cpp
    # v0.17.10 vendored MIT cores (see NOTICES.md). r8brain and the
    # pitch shifter are header-only; these are the compiled units.
    source/vendor/cloudseed/Parameters.cpp
    source/vendor/cloudseed/DSP/Biquad.cpp
    source/vendor/cloudseed/DSP/RandomBuffer.cpp
    source/vendor/daisysp/Effects/autowah.cpp
    source/vendor/daisysp/Effects/phaser.cpp
    source/vendor/daisysp/Effects/flanger.cpp
    source/vendor/daisysp/Control/phasor.cpp)
# Vendored code: silence its warnings, keep TLM warnings strict.
if(NOT MSVC)
    set_source_files_properties(
        source/vendor/cloudseed/Parameters.cpp
        source/vendor/cloudseed/DSP/Biquad.cpp
        source/vendor/cloudseed/DSP/RandomBuffer.cpp
        source/vendor/daisysp/Effects/autowah.cpp
        source/vendor/daisysp/Effects/phaser.cpp
        source/vendor/daisysp/Effects/flanger.cpp
        source/vendor/daisysp/Control/phasor.cpp
        PROPERTIES COMPILE_OPTIONS "-w" COMPILE_DEFINITIONS "BUFFER_SIZE=512;MAX_STR_SIZE=32")
endif()

target_compile_definitions(TLMAmp PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_include_directories(TLMAmp SYSTEM PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/source/vendor/daisysp"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/vendor/daisysp/Utility"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/vendor/daisysp/Effects"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/vendor/daisysp/Control"
    "${signalsmithdsp_SOURCE_DIR}"
    "${chowdspwdf_SOURCE_DIR}/include"
    "${cycfiq_SOURCE_DIR}/q_lib/include"
    "${cycfiinfra_SOURCE_DIR}/include")

# NAMCore registers its architecture config parsers (WaveNet/LSTM/...)
# via static initializers in otherwise-unreferenced objects. A plain
# static-lib link drops them, and every .nam load then fails with
# "No config parser registered for architecture: WaveNet" (found by
# the factory-nam harness 2026-12-22; likely Sam's long-standing
# LOAD NAM error). Force-load the whole archive.
if(APPLE)
    set(TLM_NAMCORE_LINK NAMCoreLib)
    target_link_options(TLMAmp INTERFACE "-Wl,-force_load,$<TARGET_FILE:NAMCoreLib>")
else()
    set(TLM_NAMCORE_LINK "-Wl,--whole-archive" NAMCoreLib "-Wl,--no-whole-archive")
endif()

target_link_libraries(TLMAmp
    PRIVATE
        ${TLM_NAMCORE_LINK}
        FFTConvolverLib
        RTNeural
        TLMImages
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# v0.17.5: embedded Factory High Gain capture (MIT model, see NOTICES.md)
target_compile_definitions(TLMAmp PRIVATE TLM_HAS_FACTORY_NAM=1)
