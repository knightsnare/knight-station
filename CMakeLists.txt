cmake_minimum_required(VERSION 3.22)
project(KnightStation VERSION 1.3.8)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

# ---- JUCE: use ./JUCE or ../JUCE if present, otherwise download JUCE 8.0.10
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../JUCE/CMakeLists.txt")
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../JUCE ${CMAKE_BINARY_DIR}/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.10
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(KS_FORMATS AU VST3 Standalone)
if(NOT APPLE)
    set(KS_FORMATS VST3 Standalone)
endif()

juce_add_plugin(KnightStation
    COMPANY_NAME "Knightsnare"
    COMPANY_WEBSITE "https://knightsnare.com"
    BUNDLE_ID "com.knightsnare.knightstation"
    PLUGIN_MANUFACTURER_CODE Knsn
    PLUGIN_CODE Kstn
    FORMATS ${KS_FORMATS}
    PRODUCT_NAME "Knight Station"
    DESCRIPTION "Multi-tap digital delay / reverberation processor modelled on the 1978 SST-282"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Reverb Delay
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(KnightStation)

file(GLOB KS_RESOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Resources/*)
juce_add_binary_data(KnightStationBinaryData SOURCES ${KS_RESOURCES})

target_sources(KnightStation PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetMenu.cpp)

target_include_directories(KnightStation PRIVATE Source)

target_compile_definitions(KnightStation PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(KnightStation
    PRIVATE
        KnightStationBinaryData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- offline engine renderer used by tests/run_all.sh: -DKS_BUILD_TESTS=ON
option(KS_BUILD_TESTS "Build the offline engine renderer" OFF)
if(KS_BUILD_TESTS)
    add_executable(KnightStationRender tests/ksrender.cpp)
    target_include_directories(KnightStationRender PRIVATE Source)
endif()

# ---- DAW-style host test (tools/HostTest): -DKNIGHT_HOST_TEST=ON
option(KNIGHT_HOST_TEST "Build the VST3 host test" OFF)
if(KNIGHT_HOST_TEST)
    juce_add_console_app(KSHostTest PRODUCT_NAME "KSHostTest")
    target_sources(KSHostTest PRIVATE tools/HostTest/HostTest.cpp)
    target_compile_definitions(KSHostTest PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(KSHostTest PRIVATE juce::juce_audio_processors juce::juce_audio_utils juce::juce_gui_basics juce::juce_recommended_config_flags)
endif()
