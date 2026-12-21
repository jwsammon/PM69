cmake_minimum_required(VERSION 3.22)
project(PM69 VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use a local JUCE copy if given (-DJUCE_DIR=...), otherwise download it.
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(PM_FORMATS AU VST3)
else()
    set(PM_FORMATS VST3)
endif()

juce_add_plugin(PM69
    COMPANY_NAME "Pianoman Productions"
    COMPANY_WEBSITE "https://castaspell.biz"
    BUNDLE_ID com.pianomanproductions.pm69
    PLUGIN_MANUFACTURER_CODE Pman
    PLUGIN_CODE Pm70
    FORMATS ${PM_FORMATS}
    PRODUCT_NAME "PM69"
    PLUGIN_NAME "PM69 Drum Master"
    DESCRIPTION "Drum Master - drum bus saturation, compression and loudness"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Dynamics
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(PM69Assets SOURCES Resources/pianoman_logo.png Resources/Inter-Regular.otf Resources/Inter-Bold.otf)

set(PM69_CORE Source/Engine.cpp)
target_sources(PM69 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PMLook.cpp
    Source/Presets.cpp
    Source/Licence.cpp
    Source/LicencePanel.cpp
    ${PM69_CORE})

target_compile_definitions(PM69 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(PM69
    PRIVATE juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_cryptography PM69Assets
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Optional tests: -DPM69_TESTS=ON
option(PM69_TESTS "Build tests" OFF)
if(PM69_TESTS)
    juce_add_console_app(PM69EngineTests PRODUCT_NAME "PM69EngineTests")
    target_sources(PM69EngineTests PRIVATE tools/EngineTests.cpp ${PM69_CORE})
    target_compile_definitions(PM69EngineTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(PM69EngineTests PRIVATE juce::juce_dsp juce::juce_gui_basics juce::juce_recommended_config_flags)

    juce_add_console_app(PM69PluginTests PRODUCT_NAME "PM69PluginTests")
    target_sources(PM69PluginTests PRIVATE tools/PluginTests.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/PMLook.cpp Source/Presets.cpp Source/Licence.cpp Source/LicencePanel.cpp ${PM69_CORE})
    target_compile_definitions(PM69PluginTests PRIVATE JucePlugin_Name="PM69" JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(PM69PluginTests PRIVATE juce::juce_audio_utils juce::juce_cryptography juce::juce_dsp PM69Assets juce::juce_recommended_config_flags)
endif()
