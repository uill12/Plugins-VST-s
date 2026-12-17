cmake_minimum_required(VERSION 3.22)
project(KazgrunDur VERSION 0.6.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The engine is plain C++ and builds without JUCE.
add_library(kz_engine STATIC engine/Engine.cpp)
target_include_directories(kz_engine PUBLIC engine)
set_target_properties(kz_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)

add_executable(kz_render tools/render.cpp)
target_link_libraries(kz_render PRIVATE kz_engine)

option(KZ_BUILD_PLUGIN "Build the JUCE VST3 plugin" ON)
if(KZ_BUILD_PLUGIN)
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)

    juce_add_plugin(KazgrunDur
        COMPANY_NAME "Kazgrun-dur"
        PLUGIN_MANUFACTURER_CODE Kzgd
        PLUGIN_CODE Kzg1
        FORMATS VST3 Standalone
        PRODUCT_NAME "Kazgrun-dur"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        VST3_CATEGORIES Instrument Synth
        ICON_BIG plugin/icon/icon.png
        COPY_PLUGIN_AFTER_BUILD FALSE)

    # the standalone app reaches its device manager to show the Audio & MIDI pop-up
    target_compile_definitions(KazgrunDur PRIVATE KZ_STANDALONE_HOLDER=1)

    # ASIO on Windows: point KZ_ASIO_SDK at the Steinberg ASIO SDK folder (the one holding common/)
    set(KZ_ASIO_SDK "" CACHE PATH "Steinberg ASIO SDK root (Windows only)")
    if(WIN32 AND KZ_ASIO_SDK)
        target_compile_definitions(KazgrunDur PRIVATE JUCE_ASIO=1)
        target_include_directories(KazgrunDur PRIVATE "${KZ_ASIO_SDK}/common")
        message(STATUS "Kazgrun-dur: ASIO enabled from ${KZ_ASIO_SDK}")
    endif()

    juce_add_binary_data(KazgrunFonts SOURCES
        plugin/fonts/Cinzel-SemiBold.ttf plugin/fonts/Inter-Medium.ttf plugin/fonts/JetBrainsMono-Medium.ttf plugin/icon/icon-256.png)
    set_target_properties(KazgrunFonts PROPERTIES POSITION_INDEPENDENT_CODE ON)

    target_sources(KazgrunDur PRIVATE plugin/PluginProcessor.cpp plugin/Presets.cpp plugin/PluginEditor.cpp)
    target_compile_definitions(KazgrunDur PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
    target_link_libraries(KazgrunDur
        PRIVATE kz_engine KazgrunFonts juce::juce_audio_utils
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

    # Offscreen editor snapshot tool, for checking the GUI without a DAW
    juce_add_console_app(kz_presets PRODUCT_NAME "kz_presets")
    target_sources(kz_presets PRIVATE tools/render_presets.cpp plugin/PluginProcessor.cpp plugin/Presets.cpp plugin/PluginEditor.cpp)
    target_include_directories(kz_presets PRIVATE plugin)
    target_compile_definitions(kz_presets PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(kz_presets PRIVATE kz_engine KazgrunFonts juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(kz_snapshot PRODUCT_NAME "kz_snapshot")
    target_sources(kz_snapshot PRIVATE tools/snapshot.cpp plugin/PluginProcessor.cpp plugin/Presets.cpp plugin/PluginEditor.cpp)
    target_include_directories(kz_snapshot PRIVATE plugin)
    target_compile_definitions(kz_snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(kz_snapshot PRIVATE kz_engine KazgrunFonts juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
