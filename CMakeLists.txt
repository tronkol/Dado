cmake_minimum_required(VERSION 3.22)
project(DADO VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(DADO_JUCE_DIR "" CACHE PATH "Local JUCE checkout (empty = download JUCE 8.0.4)")
option(DADO_BUILD_PLUGIN "Build the plugin (AU/VST3/Standalone)" ON)
option(DADO_BUILD_RENDER "Build the headless render/test tool" OFF)

if(DADO_JUCE_DIR)
    add_subdirectory(${DADO_JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(DADO_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

if(DADO_BUILD_PLUGIN)
    juce_add_plugin(DADO
        COMPANY_NAME "tronkol"
        BUNDLE_ID com.tronkol.dado
        PLUGIN_MANUFACTURER_CODE Trnk
        PLUGIN_CODE Dado
        FORMATS AU VST3 Standalone
        PRODUCT_NAME "DADO"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        VST3_CATEGORIES Instrument Synth Generator
        COPY_PLUGIN_AFTER_BUILD FALSE)

    target_sources(DADO PRIVATE ${DADO_SOURCES})
    target_compile_definitions(DADO PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(DADO
        PRIVATE juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endif()

if(DADO_BUILD_RENDER)
    juce_add_console_app(DadoRender PRODUCT_NAME "DadoRender")
    target_sources(DadoRender PRIVATE Render/RenderMain.cpp ${DADO_SOURCES})
    target_compile_definitions(DadoRender PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(DadoRender PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
