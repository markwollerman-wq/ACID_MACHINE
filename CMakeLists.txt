cmake_minimum_required(VERSION 3.22)

# Must be set before project(): universal Mac build (Apple Silicon + Intel)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(AcidMid VERSION 1.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE is downloaded automatically the first time you configure.
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(AcidMid
    COMPANY_NAME                "WOLLER"
    BUNDLE_ID                   com.woller.acidmid
    PRODUCT_NAME                "Acid Mid"
    PLUGIN_MANUFACTURER_CODE    Wolr
    PLUGIN_CODE                 Acm1
    FORMATS                     VST3 AU Standalone
    IS_SYNTH                    TRUE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           TRUE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Instrument Synth Generator
    AU_MAIN_TYPE                kAudioUnitType_MusicDevice)

target_sources(AcidMid PRIVATE
    Source/AcidEngine.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(AcidMid PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AcidMid
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Test tools (not needed for the plugin): the engine printed as step grids, and the
# plugin driven by a fake host that renders audio and saves screenshots.
option(AM_BUILD_TESTS "Build the test tools" OFF)
if(AM_BUILD_TESTS)
    juce_add_console_app(AcidMidEngineTest PRODUCT_NAME "AcidMidEngineTest")
    target_sources(AcidMidEngineTest PRIVATE Source/AcidEngine.cpp Tools/EngineTest.cpp)
    target_compile_definitions(AcidMidEngineTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(AcidMidEngineTest PRIVATE juce::juce_core juce::juce_audio_basics juce::juce_recommended_config_flags)

    juce_add_gui_app(AcidMidRenderTest PRODUCT_NAME "AcidMidRenderTest")
    target_sources(AcidMidRenderTest PRIVATE Source/AcidEngine.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Tools/RenderTest.cpp)
    target_compile_definitions(AcidMidRenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Acid Mid" JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(AcidMidRenderTest PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
