cmake_minimum_required(VERSION 3.22)

# Universal macOS binaries (Apple silicon + Intel) with a broad minimum OS,
# so the plugins load in Intel DAWs, under Rosetta, and on older systems.
# Must be set before project(). Ignored on non-Apple platforms.
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal macOS binaries")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(MSG VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# ------------------------------------------------------------------
# JUCE (fetched at configure time, pinned for reproducible builds)
# ------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.10
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# ON for local dev convenience (plugins land straight in the user's plugin
# folders); CI turns it OFF and ships the bundles as artifacts instead.
option(MSG_COPY_PLUGIN "Copy built plugins into the system plugin folders" ON)

# The logo, shared by both plugins. Replace assets/logo.png and rebuild to swap it.
juce_add_binary_data(MsgAssets SOURCES assets/logo.png)

set(MSG_DEFINES JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)

# ------------------------------------------------------------------
# MSG: autotune plus the vocal chain
# ------------------------------------------------------------------
juce_add_plugin(MSG
    PRODUCT_NAME                "MSG"
    COMPANY_NAME                "AutismIdol"
    BUNDLE_ID                   "com.autismidol.msg"
    PLUGIN_MANUFACTURER_CODE    Blze
    PLUGIN_CODE                 Msgv
    FORMATS                     VST3 AU Standalone
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${MSG_COPY_PLUGIN}
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT  "MSG needs audio input for the standalone app."
    VST3_CATEGORIES             "Fx" "Pitch Shift" "Dynamics"
    AU_MAIN_TYPE                "kAudioUnitType_Effect"
)

target_sources(MSG PRIVATE
    source/vocal/VocalProcessor.cpp
    source/vocal/VocalEditor.cpp
    source/vocal/VocalEntry.cpp
)

# ------------------------------------------------------------------
# MSG Master: Auto EQ and loudness for the whole song
# ------------------------------------------------------------------
juce_add_plugin(MSGMaster
    PRODUCT_NAME                "MSG Master"
    COMPANY_NAME                "AutismIdol"
    BUNDLE_ID                   "com.autismidol.msgmaster"
    PLUGIN_MANUFACTURER_CODE    Blze
    PLUGIN_CODE                 Msgm
    FORMATS                     VST3 AU Standalone
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${MSG_COPY_PLUGIN}
    VST3_CATEGORIES             "Fx" "Mastering" "Dynamics"
    AU_MAIN_TYPE                "kAudioUnitType_Effect"
)

target_sources(MSGMaster PRIVATE
    source/master/MasterProcessor.cpp
    source/master/MasterEditor.cpp
    source/master/MasterEntry.cpp
)

foreach(target MSG MSGMaster)
    target_include_directories(${target} PRIVATE source)
    target_compile_definitions(${target} PUBLIC ${MSG_DEFINES})
    target_link_libraries(${target}
        PRIVATE
            MsgAssets
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags
    )
endforeach()

# ------------------------------------------------------------------
# Tests
# ------------------------------------------------------------------
enable_testing()

# Autotune engine tests (pure C++, no JUCE needed)
add_executable(HardTuneDspTests tests/DspTests.cpp)
target_include_directories(HardTuneDspTests PRIVATE source)
target_compile_features(HardTuneDspTests PRIVATE cxx_std_17)
add_test(NAME DspTests COMMAND HardTuneDspTests)

# Full plugin tests: runs every preset of both plugins and checks the sound.
option(MSG_BUILD_TESTS "Build the MSG plugin test program" OFF)
if(MSG_BUILD_TESTS)
    juce_add_console_app(MSGTests PRODUCT_NAME "MSGTests")
    target_sources(MSGTests PRIVATE
        tests/MsgTests.cpp
        source/vocal/VocalProcessor.cpp
        source/vocal/VocalEditor.cpp
        source/master/MasterProcessor.cpp
        source/master/MasterEditor.cpp
    )
    target_include_directories(MSGTests PRIVATE source)
    target_compile_definitions(MSGTests PRIVATE ${MSG_DEFINES})
    target_link_libraries(MSGTests PRIVATE
        MsgAssets
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
    )
endif()
