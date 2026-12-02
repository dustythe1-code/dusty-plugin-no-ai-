cmake_minimum_required(VERSION 3.22)
project(Grave808 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(G808_COPY "Copy plugin into the system plugin folder after build" OFF)

# JUCE is downloaded automatically at configure time (needs internet once).
include(FetchContent)
set(JUCE_TAG "8.0.4" CACHE STRING "JUCE git tag to use")
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG ${JUCE_TAG}
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Grave808
    COMPANY_NAME "dusty"
    PLUGIN_MANUFACTURER_CODE Gr08
    PLUGIN_CODE G808
    FORMATS VST3 Standalone          # add AU on macOS: FORMATS AU VST3 Standalone
    PRODUCT_NAME "dustyiscool1"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD ${G808_COPY})

target_sources(Grave808 PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_include_directories(Grave808 PRIVATE src)

target_compile_definitions(Grave808 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Grave808 PRIVATE
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
