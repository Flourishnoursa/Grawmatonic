cmake_minimum_required(VERSION 3.22)

project(Grawmatonic VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# JUCE: use a local copy if GRAWMATONIC_JUCE_DIR is given, otherwise download
# JUCE 8.0.9 automatically (needs an internet connection the first time).
# ---------------------------------------------------------------------------
set(GRAWMATONIC_JUCE_DIR "" CACHE PATH "Optional path to a local JUCE checkout")

if(GRAWMATONIC_JUCE_DIR)
    add_subdirectory(${GRAWMATONIC_JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.9.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# Build VST3 (and a Standalone app for quick testing without a DAW).
set(GRAWMATONIC_FORMATS VST3 Standalone)

juce_add_plugin(Grawmatonic
    COMPANY_NAME "Grawmatonic"
    PLUGIN_MANUFACTURER_CODE Grwm
    PLUGIN_CODE Grw1
    FORMATS ${GRAWMATONIC_FORMATS}
    PRODUCT_NAME "Grawmatonic"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Modulation
)

juce_add_binary_data(GrawmatonicData
    SOURCES Resources/Barlow-ExtraLight.ttf
            Resources/Barlow-Light.ttf
            Resources/Barlow-Regular.ttf
)

target_sources(Grawmatonic PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/VinylDSP.cpp
    Source/ScaleFilter.cpp
)

target_compile_definitions(Grawmatonic PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(Grawmatonic
    PRIVATE
        GrawmatonicData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
