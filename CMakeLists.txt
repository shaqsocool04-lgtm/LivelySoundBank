cmake_minimum_required(VERSION 3.22)
project(LivelySoundBank VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: uses ./JUCE if present, otherwise downloads it.
if (EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt)
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.8 GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3)
if (APPLE)
    list(APPEND FORMATS AU)
endif()

juce_add_plugin(LivelySoundBank
    COMPANY_NAME "UltraPitch"
    PLUGIN_MANUFACTURER_CODE Upau
    PLUGIN_CODE LsBk
    FORMATS ${FORMATS}
    PRODUCT_NAME "Lively Sound Bank"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Sampler
    BUNDLE_ID com.ultrapitch.livelysoundbank)

target_sources(LivelySoundBank PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(LivelySoundBank PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

target_link_libraries(LivelySoundBank
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

add_executable(dsp_test tests/dsp_test.cpp)

# End-to-end test of the plugin code (needs no audio hardware)
add_executable(plugin_test tests/plugin_test.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(plugin_test PRIVATE Source)
target_compile_definitions(plugin_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_STANDALONE_APPLICATION=0 JucePlugin_Build_Standalone=0)
target_link_libraries(plugin_test PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_audio_formats
    juce::juce_recommended_config_flags)

# Dev tool: screenshots of every tab (not part of the plugin)
add_executable(shot EXCLUDE_FROM_ALL tests/shot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(shot PRIVATE Source)
target_compile_definitions(shot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_STANDALONE_APPLICATION=0 JucePlugin_Build_Standalone=0)
target_link_libraries(shot PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_audio_formats juce::juce_recommended_config_flags)
