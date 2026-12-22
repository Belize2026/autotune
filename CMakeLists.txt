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

# The logo, shared by all the plugins. Replace assets/logo.png and rebuild to swap it.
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
# MSG Doubler: makes a double of your vocal, and can record it to a file
# ------------------------------------------------------------------
juce_add_plugin(MSGDoubler
    PRODUCT_NAME                "MSG Doubler"
    COMPANY_NAME                "AutismIdol"
    BUNDLE_ID                   "com.autismidol.msgdoubler"
    PLUGIN_MANUFACTURER_CODE    Blze
    PLUGIN_CODE                 Msgd
    FORMATS                     VST3 AU Standalone
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${MSG_COPY_PLUGIN}
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT  "MSG Doubler needs audio input for the standalone app."
    VST3_CATEGORIES             "Fx" "Pitch Shift"
    AU_MAIN_TYPE                "kAudioUnitType_Effect"
)

target_sources(MSGDoubler PRIVATE
    source/doubler/DoublerProcessor.cpp
    source/doubler/DoublerEditor.cpp
    source/doubler/DoublerEntry.cpp
)

# ------------------------------------------------------------------
# Master Enhancer: Auto EQ, EQ, stem tools and loudness.
# It keeps the old MSG Master plugin code, so old projects still open with it.
# ------------------------------------------------------------------
juce_add_plugin(MasterEnhancer
    PRODUCT_NAME                "Master Enhancer"
    COMPANY_NAME                "AutismIdol"
    BUNDLE_ID                   "com.autismidol.masterenhancer"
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

target_sources(MasterEnhancer PRIVATE
    source/master/MasterProcessor.cpp
    source/master/MasterEditor.cpp
    source/master/MasterEntry.cpp
)

# ------------------------------------------------------------------
# Bass Enhancer: weight, crunch, phone bass, kick ducking and pump for 808s and basses
# ------------------------------------------------------------------
juce_add_plugin(BassEnhancer
    PRODUCT_NAME                "Bass Enhancer"
    COMPANY_NAME                "AutismIdol"
    BUNDLE_ID                   "com.autismidol.bassenhancer"
    PLUGIN_MANUFACTURER_CODE    Blze
    PLUGIN_CODE                 Msgb
    FORMATS                     VST3 AU Standalone
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     ${MSG_COPY_PLUGIN}
    VST3_CATEGORIES             "Fx" "Distortion" "Dynamics"
    AU_MAIN_TYPE                "kAudioUnitType_Effect"
)

target_sources(BassEnhancer PRIVATE
    source/bass/BassProcessor.cpp
    source/bass/BassEditor.cpp
    source/bass/BassEntry.cpp
)

foreach(target MSG MSGDoubler MasterEnhancer BassEnhancer)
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

# Full plugin tests: runs every preset of every plugin and checks the sound.
option(MSG_BUILD_TESTS "Build the MSG plugin test program" OFF)
if(MSG_BUILD_TESTS)
    juce_add_console_app(MSGTests PRODUCT_NAME "MSGTests")
    target_sources(MSGTests PRIVATE
        tests/MsgTests.cpp
        source/vocal/VocalProcessor.cpp
        source/vocal/VocalEditor.cpp
        source/master/MasterProcessor.cpp
        source/master/MasterEditor.cpp
        source/doubler/DoublerProcessor.cpp
        source/doubler/DoublerEditor.cpp
        source/bass/BassProcessor.cpp
        source/bass/BassEditor.cpp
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
