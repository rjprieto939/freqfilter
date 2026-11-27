cmake_minimum_required(VERSION 3.22)

project(FreqFilter VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# macOS: binario universal (Apple Silicon + Intel)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()

# Windows: runtime estático (no requiere instalar Visual C++ Redistributable)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(FreqFilter
    COMPANY_NAME                "FreqFilter Audio"
    COMPANY_WEBSITE             "https://github.com"
    BUNDLE_ID                   com.freqfilter.freqfilter
    PLUGIN_MANUFACTURER_CODE    FqFl
    PLUGIN_CODE                 Fq3e
    FORMATS                     VST3
    PRODUCT_NAME                "FreqFilter"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx EQ
    VST3_AUTO_MANIFEST          FALSE)

target_sources(FreqFilter PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/EQDisplay.cpp)

target_compile_definitions(FreqFilter PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(FreqFilter
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# --- Pruebas (opcional, solo desarrollo): cmake -DFF_BUILD_TESTS=ON
option(FF_BUILD_TESTS "Build offline test tool" OFF)
if(FF_BUILD_TESTS)
    juce_add_gui_app(FreqFilterTest PRODUCT_NAME "FreqFilterTest")
    target_sources(FreqFilterTest PRIVATE
        Tests/TestMain.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/EQDisplay.cpp)
    target_compile_definitions(FreqFilterTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="FreqFilter" JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(FreqFilterTest PRIVATE juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
