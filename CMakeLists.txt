cmake_minimum_required(VERSION 3.22)

project(GLADVOX VERSION 0.2.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(GLADVOX_ENABLE_ASIO "Enable Steinberg ASIO SDK support (Windows)" ON)
set(ASIOSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/asiosdk" CACHE PATH "Path to Steinberg ASIO SDK root")

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

set(GLADVOX_ASIO_FLAG 0)
set(GLADVOX_ASIO_INCLUDE "")

if(WIN32 AND GLADVOX_ENABLE_ASIO)
    if(EXISTS "${ASIOSDK_DIR}/common/iasiodrv.h")
        set(GLADVOX_ASIO_FLAG 1)
        set(GLADVOX_ASIO_INCLUDE "${ASIOSDK_DIR}/common")
        message(STATUS "GLADVOX: Steinberg ASIO SDK found at ${ASIOSDK_DIR} -> JUCE_ASIO=1")
    else()
        message(WARNING "GLADVOX: ASIO SDK not found at ${ASIOSDK_DIR}/common/iasiodrv.h. Building with JUCE_ASIO=0 (WASAPI/DirectSound only).")
    endif()
endif()

juce_add_binary_data(GladvoxAssets SOURCES
    assets/gladmix_logo.png
    assets/gladvox_opening_futuristic.wav
)

juce_add_gui_app(GLADVOX
    PRODUCT_NAME "GLADVOX"
    COMPANY_NAME "GLAD Audio"
    BUNDLE_ID "com.gladaudio.gladvox"
    VERSION "0.2.1"
)

target_sources(GLADVOX PRIVATE
    Main.cpp
    MainComponent.cpp
    MainComponent.h
    BuiltInNoiseGate.h
    ChoirLooper.h
    CueManager.h
    ChainModel.h
    SoundpadEngine.h
    MidiLearnMap.h
    GladvoxLookAndFeel.h
    PluginHostManager.h
    VstBrowserPopup.h
    AudioHostEngine.h
)

target_include_directories(GLADVOX PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${GLADVOX_ASIO_INCLUDE}
)

if(MSVC)
    target_compile_options(GLADVOX PRIVATE /utf-8)
endif()

target_compile_definitions(GLADVOX PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:GLADVOX,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:GLADVOX,JUCE_VERSION>"
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=0
    JUCE_WASAPI=1
    JUCE_DIRECTSOUND=1
    JUCE_ASIO=${GLADVOX_ASIO_FLAG}
    JUCE_STRICT_REFCOUNTEDPOINTER=1
)

target_link_libraries(GLADVOX PRIVATE
    GladvoxAssets
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_audio_utils
    juce::juce_core
    juce::juce_data_structures
    juce::juce_events
    juce::juce_graphics
    juce::juce_gui_basics
    juce::juce_gui_extra
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
