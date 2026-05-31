cmake_minimum_required(VERSION 3.22)

project(RareSteak VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

# --- Options -----------------------------------------------------------------
option(RARESTEAK_BUILD_CLAP  "Build the CLAP format via clap-juce-extensions" ON)
option(RARESTEAK_BUILD_TESTS "Build the offline DSP test harness"             ON)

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

# --- clap-juce-extensions (optional) -----------------------------------------
if(RARESTEAK_BUILD_CLAP)
    FetchContent_Declare(clap-juce-extensions
        GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
        GIT_TAG        main
        GIT_PROGRESS   TRUE)
    FetchContent_MakeAvailable(clap-juce-extensions)
endif()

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
    src/PluginEditor.cpp)

target_compile_definitions(RareSteak PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0      # permitted for GPLv3 builds
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(RareSteak
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(RARESTEAK_BUILD_CLAP)
    clap_juce_extensions_plugin(TARGET RareSteak
        CLAP_ID       "com.rare-steak.rare-steak"
        CLAP_FEATURES audio-effect mastering mixing)
endif()
