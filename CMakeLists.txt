cmake_minimum_required(VERSION 3.22)

project(Simple606 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.6
)
FetchContent_MakeAvailable(JUCE)

execute_process(COMMAND git rev-parse --short HEAD WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} OUTPUT_VARIABLE S606_BUILD_ID OUTPUT_STRIP_TRAILING_WHITESPACE)

# S-116 UI kit (vendored, header-only INTERFACE library) - see external/s116-ui
add_subdirectory(external/s116-ui ${CMAKE_BINARY_DIR}/s116_ui)

juce_add_plugin(Simple606
    COMPANY_NAME "OpenSource"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    PLUGIN_MANUFACTURER_CODE OpnS
    PLUGIN_CODE S606
    FORMATS VST3 Standalone
    PRODUCT_NAME "Simple 606"
)

target_sources(Simple606
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
)

target_include_directories(Simple606
    PRIVATE
        Source
)

target_compile_definitions(Simple606
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_MODAL_LOOPS_PERMITTED=1
        S606_BUILD_ID="${S606_BUILD_ID}"
)

option(S606_ENABLE_DEBUG_AUDIT "Enable debug/audit code (default OFF)" OFF)
if(S606_ENABLE_DEBUG_AUDIT)
    target_compile_definitions(Simple606 PRIVATE S606_ENABLE_DEBUG_AUDIT=1)
endif()

target_link_libraries(Simple606
    PRIVATE
        s116_ui
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_basics
        juce::juce_gui_extra
        juce::juce_recommended_warning_flags
)
