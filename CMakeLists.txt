cmake_minimum_required(VERSION 3.22)

project(RareSteak VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

# --- Options -----------------------------------------------------------------
option(RARESTEAK_BUILD_CLAP  "Build the CLAP format via clap-juce-extensions" ON)
option(RARESTEAK_BUILD_TESTS "Build the offline DSP test harness"             ON)

# Build dependencies (libebur128) as static libs linked into the plugin.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# Keep fetched deps outside the build tree so cleaning build/ never re-downloads
# the (large) JUCE checkout. This directory is git-ignored.
set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/.deps" CACHE PATH "")

include(FetchContent)

# --- JUCE --------------------------------------------------------------------
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.13
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE)
FetchContent_MakeAvailable(JUCE)

# --- libebur128 (BS.1770 loudness + true peak) -------------------------------
# v1.2.6 ships an ancient cmake_minimum_required that CMake 4.x refuses. This is
# the documented escape hatch; scoped here so it only affects this dependency.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
FetchContent_Declare(libebur128
    GIT_REPOSITORY https://github.com/jiixyj/libebur128.git
    GIT_TAG        v1.2.6
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(libebur128)
unset(CMAKE_POLICY_VERSION_MINIMUM)

# --- clap-juce-extensions (optional) -----------------------------------------
if(RARESTEAK_BUILD_CLAP)
    FetchContent_Declare(clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG        main
        GIT_PROGRESS   TRUE)
    FetchContent_MakeAvailable(clap-juce-extensions)
endif()

# --- Shared DSP / analysis sources (used by the plugin and the test harness) -
set(RARESTEAK_DSP_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/src/analysis/LoudnessMeter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/analysis/SpectrumAnalyzer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/analysis/Analyzer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/Limiter.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/Maximizer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/Equalizer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp/MultibandDynamics.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/assistant/Assistant.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/assistant/ReferenceAnalyzer.cpp)

# --- The plugin --------------------------------------------------------------
juce_add_plugin(RareSteak
    COMPANY_NAME              "rare-steak"
    PLUGIN_MANUFACTURER_CODE  Rste
    PLUGIN_CODE               Rst1
    FORMATS                   AU VST3 Standalone
    PRODUCT_NAME              "rare-steak"
    BUNDLE_ID                 "com.rare-steak.rare-steak"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD   TRUE
    VST3_CATEGORIES           Fx Mastering EQ Dynamics
    AU_MAIN_TYPE              kAudioUnitType_Effect
    DESCRIPTION               "Intelligent hip-hop mastering")

target_sources(RareSteak PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    ${RARESTEAK_DSP_SOURCES})

target_include_directories(RareSteak PRIVATE src ${libebur128_SOURCE_DIR}/ebur128)

target_compile_definitions(RareSteak PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0      # permitted under JUCE's GPL or commercial terms
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(RareSteak
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        ebur128
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(RARESTEAK_BUILD_CLAP)
    clap_juce_extensions_plugin(TARGET RareSteak
        CLAP_ID       "com.rare-steak.rare-steak"
        CLAP_FEATURES audio-effect mastering mixing)
endif()

# --- Offline test harness ----------------------------------------------------
if(RARESTEAK_BUILD_TESTS)
    juce_add_console_app(RareSteakTests PRODUCT_NAME "rare-steak-tests")

    target_sources(RareSteakTests PRIVATE
        tests/main.cpp
        src/analysis/LoudnessMeter.cpp
        src/analysis/SpectrumAnalyzer.cpp
        src/dsp/Limiter.cpp
        src/assistant/Assistant.cpp)

    target_include_directories(RareSteakTests PRIVATE src ${libebur128_SOURCE_DIR}/ebur128)

    target_compile_definitions(RareSteakTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_STANDALONE_APPLICATION=1)

    target_link_libraries(RareSteakTests
        PRIVATE
            juce::juce_dsp
            juce::juce_audio_basics
            juce::juce_audio_processors
            ebur128
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()
