cmake_minimum_required(VERSION 3.22)

project(BETONFX VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
endif()

option(BETONFX_GENERIC_EDITOR "Use JUCE's generic parameter editor instead of the custom GUI" OFF)
option(BETONFX_BUILD_TESTS "Build the offline DSP test runner" ON)
option(BETONFX_BUILD_SNAPSHOT "Build a tool that renders the editor to PNG files" OFF)
option(BETONFX_COPY_AFTER_BUILD "Copy plugins into the system plugin folders after building" OFF)

# ---------------------------------------------------------------------------
# JUCE: use a local checkout in ./JUCE if present, otherwise download it.
# ---------------------------------------------------------------------------
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(BETONFX_FORMATS VST3)
if(APPLE)
    list(APPEND BETONFX_FORMATS AU)
endif()

juce_add_plugin(BETONFX
    COMPANY_NAME                "BETONFX"
    COMPANY_WEBSITE             ""
    BUNDLE_ID                   "com.betonfx.betonfx"
    PLUGIN_MANUFACTURER_CODE    Btfx
    PLUGIN_CODE                 Btn1
    FORMATS                     ${BETONFX_FORMATS}
    PRODUCT_NAME                "BETONFX"
    DESCRIPTION                 "Melody transformer: slicer, pitch, time, granular, space"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Fx Delay Reverb Pitch Shift
    AU_MAIN_TYPE                kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD     ${BETONFX_COPY_AFTER_BUILD})

juce_add_binary_data(BETONFX_Data
    NAMESPACE BetonData
    SOURCES
        Resources/Fonts/RussoOne-Regular.ttf
        Resources/Fonts/BlackOpsOne-Regular.ttf
        Resources/UI/Oswald-Bold.ttf
        Resources/UI/Oswald-Medium.ttf
        Resources/UI/Oswald-SemiBold.ttf
        Resources/UI/VT323.ttf
        Resources/UI/bg.jpg
        Resources/UI/glassA_crt_main.png
        Resources/UI/glassA_crt_scope.png
        Resources/UI/glassA_vu_IN.png
        Resources/UI/glassA_vu_OUT.png
        Resources/UI/glassA_win_deck.png
        Resources/UI/glassA_win_echo.png
        Resources/UI/glassA_win_film.png
        Resources/UI/glassA_win_grain.png
        Resources/UI/glassA_win_radio.png
        Resources/UI/glassM_crt_main.png
        Resources/UI/glassM_crt_scope.png
        Resources/UI/glassM_vu_IN.png
        Resources/UI/glassM_vu_OUT.png
        Resources/UI/glassM_win_deck.png
        Resources/UI/glassM_win_echo.png
        Resources/UI/glassM_win_film.png
        Resources/UI/glassM_win_grain.png
        Resources/UI/glassM_win_radio.png
        Resources/UI/knob_big.png
        Resources/UI/knob_small.png
        Resources/UI/lit.jpg
        Resources/UI/reel_empty.png
        Resources/UI/reel_full.png
        Resources/UI/stepkeys_16.png
        Resources/UI/stepkeys_32.png
        Resources/UI/stepkeys_8.png
        Resources/UI/vuface_IN.png
        Resources/UI/vuface_OUT.png
        Resources/UI/winbase_deck.png
        Resources/UI/winbase_echo.png
        Resources/UI/winbase_film.png
        Resources/UI/winbase_grain.png
        Resources/UI/winbase_radio.png)

set(BETONFX_SOURCES
    Source/PluginProcessor.cpp
    Source/Parameters.cpp
    Source/Macros.cpp
    Source/Presets.cpp
    Source/Randomizer.cpp
    Source/PresetGenerator.cpp)

set(BETONFX_GUI_SOURCES
    Source/gui/BetonLookAndFeel.cpp
    Source/gui/Textures.cpp
    Source/gui/Widgets.cpp
    Source/gui/StepGrid.cpp
    Source/gui/MacroPanel.cpp
    Source/gui/GeneratorPanel.cpp
    Source/gui/ConsoleAssets.cpp
    Source/gui/Console.cpp
    Source/gui/PluginEditor.cpp)

target_sources(BETONFX PRIVATE ${BETONFX_SOURCES})
if(NOT BETONFX_GENERIC_EDITOR)
    target_sources(BETONFX PRIVATE ${BETONFX_GUI_SOURCES})
endif()

target_include_directories(BETONFX PRIVATE Source)

# Sources contain UTF-8 (Cyrillic labels)
if(MSVC)
    target_compile_options(BETONFX PRIVATE /utf-8)
endif()

target_compile_definitions(BETONFX
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        BETONFX_GENERIC_EDITOR=$<BOOL:${BETONFX_GENERIC_EDITOR}>
        BETONFX_VERSION_STRING="${PROJECT_VERSION}")

target_link_libraries(BETONFX
    PRIVATE
        BETONFX_Data
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Offline test runner: feeds synthetic melodies through the processor with a
# simulated host playhead and checks timing, latency, scale snapping and
# real-time safety invariants.
# ---------------------------------------------------------------------------
if(BETONFX_BUILD_TESTS)
    juce_add_console_app(BETONFX_Tests PRODUCT_NAME "BETONFX_Tests")
    target_sources(BETONFX_Tests PRIVATE tests/DspTests.cpp ${BETONFX_SOURCES})
    target_include_directories(BETONFX_Tests PRIVATE Source)
    target_compile_definitions(BETONFX_Tests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0
        BETONFX_GENERIC_EDITOR=1 BETONFX_TEST_BUILD=1
        BETONFX_VERSION_STRING="${PROJECT_VERSION}")
    target_link_libraries(BETONFX_Tests PRIVATE
        BETONFX_Data
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------------------
# Snapshot tool: renders the custom editor at 100/150/200 % into PNG files.
# ---------------------------------------------------------------------------
if(BETONFX_BUILD_SNAPSHOT)
    juce_add_console_app(BETONFX_Snapshot PRODUCT_NAME "BETONFX_Snapshot")
    target_sources(BETONFX_Snapshot PRIVATE tests/Snapshot.cpp ${BETONFX_SOURCES} ${BETONFX_GUI_SOURCES})
    target_include_directories(BETONFX_Snapshot PRIVATE Source)
    target_compile_definitions(BETONFX_Snapshot PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_DISPLAY_SPLASH_SCREEN=0
        BETONFX_GENERIC_EDITOR=0 BETONFX_VERSION_STRING="${PROJECT_VERSION}")
    target_link_libraries(BETONFX_Snapshot PRIVATE
        BETONFX_Data juce::juce_audio_utils juce::juce_dsp
        juce::juce_recommended_config_flags)
endif()
