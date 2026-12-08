# JUCE: use -DSIDB_JUCE_PATH=<checkout> to avoid downloading.
set(SIDB_JUCE_VERSION 8.0.9)
if(SIDB_JUCE_PATH)
    add_subdirectory(${SIDB_JUCE_PATH} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                              GIT_TAG ${SIDB_JUCE_VERSION} GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(SIDB_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SIDB_FORMATS AU)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        message(STATUS "Tip: pass -DCMAKE_OSX_ARCHITECTURES=\"arm64;x86_64\" for a universal binary")
    endif()
endif()

juce_add_plugin(SlapItDaBass
    PRODUCT_NAME "Slap It Da Bass"
    COMPANY_NAME "Sacred Hills Studio"
    BUNDLE_ID com.sacredhills.slapitdabass
    PLUGIN_MANUFACTURER_CODE Shil
    PLUGIN_CODE Sidb
    FORMATS ${SIDB_FORMATS}
    VST3_CATEGORIES Fx Distortion
    AU_MAIN_TYPE kAudioUnitType_Effect
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Slap It Da Bass needs audio input to process your instrument."
    ICON_BIG "${CMAKE_SOURCE_DIR}/Assets/Icons/icon.png"
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(SlapItDaBass)

set(SIDB_PLUGIN_SOURCES
    Source/PluginProcessor/PluginProcessor.cpp
    Source/PluginEditor/PluginEditor.cpp
    Source/Presets/PresetManager.cpp)
target_sources(SlapItDaBass PRIVATE ${SIDB_PLUGIN_SOURCES})
target_include_directories(SlapItDaBass PUBLIC Source)

target_compile_definitions(SlapItDaBass PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    SIDB_VERSION="${PROJECT_VERSION}")

target_link_libraries(SlapItDaBass
    PRIVATE sidb_dsp juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

if(UNIX AND NOT APPLE)
    include(cmake/Packaging.cmake)
endif()

if(SIDB_BUILD_TESTS)
    juce_add_console_app(sidb_plugin_tests PRODUCT_NAME "sidb_plugin_tests")
    juce_generate_juce_header(sidb_plugin_tests)
    target_sources(sidb_plugin_tests PRIVATE Tests/Plugin/PluginTests.cpp ${SIDB_PLUGIN_SOURCES})
    target_include_directories(sidb_plugin_tests PRIVATE Source)
    target_compile_definitions(sidb_plugin_tests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Slap It Da Bass" SIDB_VERSION="${PROJECT_VERSION}")
    target_link_libraries(sidb_plugin_tests PRIVATE sidb_dsp juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags)
    add_test(NAME plugin COMMAND sidb_plugin_tests)
endif()
