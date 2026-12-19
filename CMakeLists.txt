cmake_minimum_required(VERSION 3.22)

project(DrizzaSuite VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.10
)
FetchContent_MakeAvailable(JUCE)

set(DRIZZA_ASIO_SDK_DIR "C:/hisesource/HISE-4.1.0/tools/SDK/ASIOSDK2.3" CACHE PATH "Path to Steinberg ASIO SDK")
if (WIN32 AND EXISTS "${DRIZZA_ASIO_SDK_DIR}/common/iasiodrv.h")
    set(DRIZZA_ENABLE_ASIO 1)
else()
    set(DRIZZA_ENABLE_ASIO 0)
endif()

add_library(DrizzaCommon STATIC
    Source/Common/DrizzaCommon.cpp
    Source/Common/DrizzaCommon.h
)

target_link_libraries(DrizzaCommon
    PUBLIC
        juce::juce_audio_basics
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_core
)

target_compile_definitions(DrizzaCommon
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_ASIO=${DRIZZA_ENABLE_ASIO}
)

if (DRIZZA_ENABLE_ASIO)
    target_include_directories(DrizzaCommon PUBLIC
        "${DRIZZA_ASIO_SDK_DIR}/common"
        "${DRIZZA_ASIO_SDK_DIR}/host"
        "${DRIZZA_ASIO_SDK_DIR}/host/pc"
    )
endif()

juce_add_plugin(drizza
    COMPANY_NAME reaperiani
    PLUGIN_MANUFACTURER_CODE Reap
    PLUGIN_CODE Driz
    FORMATS VST3
    PRODUCT_NAME "drizza"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
)

target_sources(drizza PRIVATE
    Source/Plugin/DrizzaPluginProcessor.cpp
    Source/Plugin/DrizzaPluginProcessor.h
    Source/Plugin/DrizzaPluginEditor.cpp
    Source/Plugin/DrizzaPluginEditor.h
)

target_link_libraries(drizza PRIVATE
    DrizzaCommon
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

juce_add_plugin(DrizzaCalibrator
    COMPANY_NAME reaperiani
    PLUGIN_MANUFACTURER_CODE Reap
    PLUGIN_CODE DrCa
    FORMATS Standalone VST3
    PRODUCT_NAME "Drizza Calibrator"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
)

target_sources(DrizzaCalibrator PRIVATE
    Source/Calibrator/CalibratorProcessor.cpp
    Source/Calibrator/CalibratorProcessor.h
    Source/Calibrator/CalibratorEditor.cpp
    Source/Calibrator/CalibratorEditor.h
)

target_link_libraries(DrizzaCalibrator PRIVATE
    DrizzaCommon
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
