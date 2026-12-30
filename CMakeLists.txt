cmake_minimum_required(VERSION 3.22)
project(StreetCoreMIDI VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE se descarga solo. Para usar una copia local: -DJUCE_DIR_LOCAL=C:/ruta/JUCE
if(JUCE_DIR_LOCAL)
    add_subdirectory(${JUCE_DIR_LOCAL} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                         GIT_TAG 8.0.8 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(StreetCoreMIDI
    PRODUCT_NAME "StreetCore MIDI"
    COMPANY_NAME "StreetCore"
    PLUGIN_MANUFACTURER_CODE Stcr
    PLUGIN_CODE Scmd
    FORMATS VST3 Standalone
    IS_SYNTH TRUE                 # FL lo carga como generador en el Channel Rack
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    VST3_CATEGORIES Instrument Generator
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(StreetCoreMIDI PRIVATE
    Source/Engine/Generator.cpp
    Source/Plugin/PluginProcessor.cpp
    Source/Plugin/PluginEditor.cpp)

target_compile_definitions(StreetCoreMIDI PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(StreetCoreMIDI
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

option(SC_BUILD_TESTS "Compilar pruebas del motor" ON)
if(SC_BUILD_TESTS)
    enable_testing()
    add_executable(EngineTests Source/Engine/Generator.cpp Tests/EngineTests.cpp)
    add_test(NAME engine COMMAND EngineTests)

    add_executable(ProcessorTests Tests/ProcessorTests.cpp)
    target_link_libraries(ProcessorTests PRIVATE StreetCoreMIDI juce::juce_audio_utils)
    add_test(NAME processor COMMAND ProcessorTests)
endif()
