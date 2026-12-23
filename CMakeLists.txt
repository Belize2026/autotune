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
# Leave out code that a plugin does not use. With this many plugins this saves a lot of space.
if(APPLE)
    add_link_options("$<$<CONFIG:Release>:-Wl,-dead_strip,-x>")
elseif(NOT MSVC)
    add_compile_options("$<$<CONFIG:Release>:-ffunction-sections;-fdata-sections>")
    add_link_options("$<$<CONFIG:Release>:-Wl,--gc-sections;-s>")
endif()

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    # From 8.0.11 the VST3 part is under the MIT licence. Do not go back to an older version.
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# ON for local dev convenience (plugins land straight in the user's plugin
# folders); CI turns it OFF and ships the bundles as artifacts instead.
option(MSG_COPY_PLUGIN "Copy built plugins into the system plugin folders" ON)
option(MSG_BUILD_TESTS "Build the MSG plugin test programs" OFF)

# The logo, shared by all the plugins. To swap it, replace assets/logo.png and make a copy
# 900 pixels wide at assets/small/logo.png. The small one goes inside the plugins.
juce_add_binary_data(MsgAssets SOURCES assets/small/logo.png)
# The word list for Lyric Pad.
juce_add_binary_data(MsgWords HEADER_NAME WordData.h NAMESPACE WordData SOURCES assets/words/words.txt.gz)
# How words sound, for Robot Popstar.
juce_add_binary_data(MsgSounds HEADER_NAME SoundData.h NAMESPACE SoundData SOURCES assets/words/sounds.txt.gz)

# Eigen: fast maths for Sample Lab. Headers only, nothing to build.
FetchContent_Declare(
    Eigen
    URL      https://gitlab.com/libeigen/eigen/-/archive/3.4.0/eigen-3.4.0.tar.gz
    URL_HASH SHA256=8586084f71f9bde545ee7fa6d00288b264a2b7ac3607b974e54d13e7162c1c72
    SOURCE_SUBDIR none
)
FetchContent_MakeAvailable(Eigen)

# JUCE_ASIO stays off: the ASIO files inside JUCE have a stricter licence.
set(MSG_DEFINES JUCE_ASIO=0 JUCE_WEB_BROWSER=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_MP3AUDIOFORMAT=1)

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
    source/vocal/KeyFinder.cpp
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

# ------------------------------------------------------------------
# JUCE is built once here and shared by every plugin. Otherwise each plugin would build its own copy.
# ------------------------------------------------------------------
add_library(MsgShared STATIC source/fx/Fx.cpp source/msg/Unlock.cpp)
target_include_directories(MsgShared PUBLIC source)
target_link_libraries(MsgShared
    PRIVATE
        MsgAssets
        juce::juce_audio_utils
        juce::juce_cryptography
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
target_compile_definitions(MsgShared
    PUBLIC ${MSG_DEFINES}
    INTERFACE $<TARGET_PROPERTY:MsgShared,COMPILE_DEFINITIONS>
)
target_include_directories(MsgShared INTERFACE $<TARGET_PROPERTY:MsgShared,INCLUDE_DIRECTORIES>)
# The product key. With no shop secret in the environment, the plugins never ask for a key. That is what we use ourselves.
# The secret must never be written into a file in this repo.
if(NOT "$ENV{MSG_SHOP_SECRET}" STREQUAL "")
    message(STATUS "This build asks for a product key")
    set_source_files_properties(source/msg/Unlock.cpp PROPERTIES COMPILE_DEFINITIONS
        "MSG_SHOP_SECRET=\"$ENV{MSG_SHOP_SECRET}\";MSG_SHOP_PAGE=\"$ENV{MSG_SHOP_PAGE}\"")
endif()
# Move JUCE's source files into MsgShared, so linking a JUCE module elsewhere only brings in its headers.
foreach(module juce_audio_basics juce_audio_devices juce_audio_formats juce_audio_processors juce_audio_utils juce_core
               juce_cryptography juce_data_structures juce_dsp juce_events juce_graphics juce_gui_basics juce_gui_extra)
    get_target_property(module_files ${module} INTERFACE_SOURCES)
    target_sources(MsgShared PRIVATE ${module_files})
    # Only the product key goes on the internet. On Linux that needs curl, which is loaded when it is needed.
    if(module STREQUAL "juce_core")
        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            set_source_files_properties(${module_files} PROPERTIES COMPILE_DEFINITIONS "JUCE_USE_CURL=1;JUCE_LOAD_CURL_SYMBOLS_LAZILY=1")
        else()
            set_source_files_properties(${module_files} PROPERTIES COMPILE_DEFINITIONS "JUCE_USE_CURL=0")
        endif()
    endif()
    set_target_properties(${module} PROPERTIES INTERFACE_SOURCES "")
endforeach()
set_target_properties(MsgShared PROPERTIES POSITION_INDEPENDENT_CODE TRUE VISIBILITY_INLINES_HIDDEN TRUE
                      C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden)

# Sample Lab's stem splitter and listener. Built for speed even in debug builds, because it does a lot of maths.
add_library(MsgLab STATIC
    source/lab/StemSplitter.cpp
    source/lab/NoteFinder.cpp
    source/lab/SongFacts.cpp
)
target_link_libraries(MsgLab PUBLIC MsgShared)
target_include_directories(MsgLab SYSTEM PRIVATE ${eigen_SOURCE_DIR})
target_compile_definitions(MsgLab PRIVATE EIGEN_MPL2_ONLY)
if(MSG_BUILD_TESTS)
    target_compile_definitions(MsgLab PRIVATE MSG_MODEL_DIR="${CMAKE_SOURCE_DIR}/assets/models")
endif()
set_target_properties(MsgLab PROPERTIES POSITION_INDEPENDENT_CODE TRUE VISIBILITY_INLINES_HIDDEN TRUE
                      C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden)

foreach(target MSG MSGDoubler MasterEnhancer BassEnhancer)
    target_link_libraries(${target} PRIVATE MsgShared MsgAssets)
endforeach()

# ------------------------------------------------------------------
# The smaller plugins. Each one is a header in source/plugins on top of source/fx.
#   msg_add_fx(<class> "<product name>" <4 letter code> <"synth" or "fx"> <VST3 category>)
# Never change a code: projects use it to find the plugin again.
# ------------------------------------------------------------------
# Every plugin as "target|product name|id". The installers and the build machine read this list.
set(MSG_PLUGINS "MSG|MSG|msg" "MSGDoubler|MSG Doubler|msgdoubler" "MasterEnhancer|Master Enhancer|masterenhancer" "BassEnhancer|Bass Enhancer|bassenhancer")
function(msg_add_fx class product code kind category)
    string(TOLOWER ${class} lower)
    if(kind STREQUAL "synth")
        set(synth TRUE)
        set(au kAudioUnitType_MusicDevice)
        set(cats Instrument ${category})
    else()
        set(synth FALSE)
        set(au kAudioUnitType_Effect)
        set(cats Fx ${category})
    endif()
    set(typing FALSE)
    if(class STREQUAL "LyricPad")
        set(typing TRUE)   # you write in this one
    endif()
    juce_add_plugin(${class}
        PRODUCT_NAME                "${product}"
        COMPANY_NAME                "AutismIdol"
        BUNDLE_ID                   "com.autismidol.${lower}"
        PLUGIN_MANUFACTURER_CODE    Blze
        PLUGIN_CODE                 ${code}
        FORMATS                     VST3 AU
        IS_SYNTH                    ${synth}
        NEEDS_MIDI_INPUT            ${synth}
        NEEDS_MIDI_OUTPUT           FALSE
        IS_MIDI_EFFECT              FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS ${typing}
        COPY_PLUGIN_AFTER_BUILD     ${MSG_COPY_PLUGIN}
        VST3_CATEGORIES             ${cats}
        AU_MAIN_TYPE                "${au}"
    )
    set(FX_CLASS ${class})
    configure_file(source/fx/Entry.cpp.in ${CMAKE_BINARY_DIR}/entries/${class}.cpp @ONLY)
    target_sources(${class} PRIVATE ${CMAKE_BINARY_DIR}/entries/${class}.cpp)
    target_link_libraries(${class} PRIVATE MsgShared MsgAssets)
    set(MSG_PLUGINS ${MSG_PLUGINS} "${class}|${product}|${lower}" PARENT_SCOPE)
endfunction()

msg_add_fx(PixelCrush       "Pixel Crush"       Mgpx fx Distortion)
msg_add_fx(Glitter          "Glitter"           Mggl fx Delay)
msg_add_fx(RaveGate         "Rave Gate"         Mgrg fx Dynamics)
msg_add_fx(TimeWarp         "Time Warp"         Mgtw fx Delay)
msg_add_fx(PumpIt           "Pump It"           Mgpi fx Dynamics)
msg_add_fx(Wobble           "Wobble"            Mgwb fx Filter)
msg_add_fx(NightcoreMachine "Nightcore Machine" Mgnc fx "Pitch Shift")
msg_add_fx(RoomCleaner      "Room Cleaner"      Mgrc fx Restoration)
msg_add_fx(OldInternet      "Old Internet"      Mgoi fx Distortion)
msg_add_fx(BigStack         "Big Stack"         Mgbs fx Modulation)
msg_add_fx(HardKick         "Hard Kick"         Mghk fx Distortion)
msg_add_fx(DreamVerb        "Dream Verb"        Mgdv fx Reverb)
msg_add_fx(EchoIdol         "Echo Idol"         Mgei fx Delay)
msg_add_fx(ChordGhost       "Chord Ghost"       Mgcg fx Modulation)
msg_add_fx(WideEyes         "Wide Eyes"         Mgwe fx Spatial)
msg_add_fx(DrumEnhancer     "Drum Enhancer"     Mgde fx Dynamics)
msg_add_fx(Maxxer           "Maxxer"            Mgmx fx Dynamics)
msg_add_fx(Dizzy            "Dizzy"             Mgdz fx Modulation)
msg_add_fx(MixBuddy         "Mix Buddy"         Mgmb fx Analyzer)
msg_add_fx(IdolSynth        "Idol Synth"        Mgis synth Synth)
msg_add_fx(DrumLab          "Drum Lab"          Mgdl synth Drum)
msg_add_fx(DropMaker        "Drop Maker"        Mgdm synth Synth)
msg_add_fx(HookMachine      "Hook Machine"      Mghm synth Synth)
msg_add_fx(SampleLab        "Sample Lab"        Mgsl synth Sampler)
msg_add_fx(HarmonySquad     "Harmony Squad"     Mghs fx "Pitch Shift")
msg_add_fx(VoiceSwap        "Voice Swap"        Mgvs fx "Pitch Shift")
msg_add_fx(RobotChoir       "Robot Choir"       Mgrb fx Modulation)
msg_add_fx(ScreamMachine    "Scream Machine"    Mgsc fx Distortion)
msg_add_fx(LevelBuddy       "Level Buddy"       Mglb fx Dynamics)
msg_add_fx(LastWord         "Last Word"         Mglw fx Delay)
msg_add_fx(OuchRemover      "Ouch Remover"      Mgor fx Restoration)
msg_add_fx(ClickFixer       "Click Fixer"       Mgcf fx Restoration)
msg_add_fx(HumSynth         "Hum to Synth"      Mght fx "Pitch Shift")
msg_add_fx(BeatboxBuddy     "Beatbox Buddy"     Mgbb fx Dynamics)
msg_add_fx(SceneGuitar      "Scene Guitar"      Mgsg synth Synth)
msg_add_fx(RaveBox          "Rave Box"          Mgrx synth Synth)
msg_add_fx(Idol808          "808 Idol"          Mg88 synth Synth)
msg_add_fx(AcidIdol         "Acid Idol"         Mgai synth Synth)
msg_add_fx(ToyBox           "Toy Box"           Mgtb synth Synth)
msg_add_fx(RubberToys       "Rubber Toys"       Mgrt synth Drum)
msg_add_fx(FakeSinger       "Fake Singer"       Mgfs synth Synth)
msg_add_fx(BreakMachine     "Break Machine"     Mgbm synth Drum)
msg_add_fx(ChordBuddy       "Chord Buddy"       Mgcb synth Synth)
msg_add_fx(GameSounds       "Game Sounds"       Mggs synth Synth)
msg_add_fx(PadLab           "Pad Lab"           Mgpl synth Sampler)
msg_add_fx(HotSauce         "Hot Sauce"         Mgho fx Distortion)
msg_add_fx(SceneAmp         "Scene Amp"         Mgsa fx Distortion)
msg_add_fx(BuildUp          "Build Up"          Mgbu fx Filter)
msg_add_fx(SliceShuffle     "Slice Shuffle"     Mgss fx Delay)
msg_add_fx(SayAh            "Say Ah"            Mgay fx Filter)
msg_add_fx(FreezeFrame      "Freeze Frame"      Mgff fx Reverb)
msg_add_fx(SpinMe           "Spin Me"           Mgsm fx Spatial)
msg_add_fx(ScratchIt        "Scratch It"        Mgsi fx Delay)
msg_add_fx(AlienRadio       "Alien Radio"       Mgar fx Modulation)
msg_add_fx(WhereAmI         "Where Am I"        Mgwa fx Reverb)
msg_add_fx(LoopPedal        "Loop Pedal"        Mglp fx Delay)
msg_add_fx(EasyEq           "Easy EQ"           Mgeq fx EQ)
msg_add_fx(EasySqueeze      "Easy Squeeze"      Mgez fx Dynamics)
msg_add_fx(CarTest          "Car Test"          Mgct fx Tools)
msg_add_fx(MakeRoom         "Make Room"         Mgmr fx Dynamics)
msg_add_fx(PitchMirror      "Pitch Mirror"      Mgpm fx Tools)
msg_add_fx(VibeMatch        "Vibe Match"        Mgvm fx EQ)
msg_add_fx(KeyBuddy         "Key Buddy"         Mgkb fx Analyzer)
msg_add_fx(SpeedShop        "Speed Shop"        Mgsp synth Sampler)
msg_add_fx(LyricPad         "Lyric Pad"         Mgly fx Tools)
msg_add_fx(SadPiano         "Sad Piano"         Mgpn synth Piano)
msg_add_fx(NoteSurgeon      "Note Surgeon"      Mgns fx "Pitch Shift")
msg_add_fx(RobotPopstar     "Robot Popstar"     Mgpo synth Synth)
msg_add_fx(HypeCrew         "Hype Crew"         Mghc fx "Pitch Shift")
msg_add_fx(VoiceCrack       "Voice Crack"       Mgvc fx "Pitch Shift")
msg_add_fx(BreatheIn        "Breathe In"        Mgbi fx Reverb)
msg_add_fx(Stardust         "Stardust"          Mgst synth Sampler)
msg_add_fx(AnythingKeys     "Anything Keys"     Mgak synth Sampler)
msg_add_fx(FlipIt           "Flip It"           Mgfi synth Sampler)
msg_add_fx(DrumSwap         "Drum Swap"         Mgds fx Dynamics)
msg_add_fx(ArpAttack        "Arp Attack"        Mgaa synth Synth)
msg_add_fx(MonsterGrowl     "Monster Growl"     Mgmg synth Synth)
msg_add_fx(KickFactory      "Kick Factory"      Mgkf synth Drum)
msg_add_fx(HatTrick         "Hat Trick"         Mgha synth Drum)
msg_add_fx(DramaQueen       "Drama Queen"       Mgdq synth Synth)
msg_add_fx(SlapHappy        "Slap Happy"        Mgsh synth Synth)
msg_add_fx(Doodle           "Doodle"            Mgdo fx Modulation)
msg_add_fx(FingerPaint      "Finger Paint"      Mgfp fx Modulation)
msg_add_fx(SplitPersonality "Split Personality" Mgsy fx Tools)
msg_add_fx(SwingSet         "Swing Set"         Mgsw fx Delay)
msg_add_fx(RainyDay         "Rainy Day"         Mgrd fx Generator)
msg_add_fx(Oops             "Oops"              Mgop fx Tools)
msg_add_fx(SideBySide       "Side By Side"      Mgsb fx Mastering)
msg_add_fx(ReadyToUpload    "Ready To Upload"   Mgru fx Mastering)
msg_add_fx(SongMap          "Song Map"          Mgso fx Tools)
msg_add_fx(BackMeUp         "Back Me Up"        Mgbk fx Tools)
msg_add_fx(WeightedBlanket  "Weighted Blanket"  Mgwt fx Dynamics)
msg_add_fx(Fidget           "Fidget"            Mgfg fx Dynamics)
msg_add_fx(Routine          "Routine"           Mgrn fx Dynamics)
msg_add_fx(OldHoodie        "Old Hoodie"        Mgoh fx Dynamics)
msg_add_fx(BigFeelings      "Big Feelings"      Mgbf fx Dynamics)
msg_add_fx(ParallelPlay     "Parallel Play"     Mgpp fx Dynamics)
msg_add_fx(EverythingAtOnce "Everything At Once" Mgeo fx Dynamics)
msg_add_fx(InsideVoice      "Inside Voice"      Mgiv fx Dynamics)
msg_add_fx(Startle          "Startle"           Mgsr fx Dynamics)
msg_add_fx(ComfortZone      "Comfort Zone"      Mgcz fx Dynamics)
msg_add_fx(SafeFood         "Safe Food"         Mgsd fx Distortion)
msg_add_fx(SocialBattery    "Social Battery"    Mgsz fx Dynamics)
msg_add_fx(Masking          "Masking"           Mgmk fx "Pitch Shift")
msg_add_fx(Echolalia        "Echolalia"         Mgec fx Delay)
msg_add_fx(Infodump         "Infodump"          Mgid fx Modulation)
msg_add_fx(Hyperfocus       "Hyperfocus"        Mghy fx EQ)
msg_add_fx(TooManyTabs      "Too Many Tabs"     Mgtt fx Modulation)
msg_add_fx(TimeBlindness    "Time Blindness"    Mgtm fx Modulation)
msg_add_fx(SensoryOverload  "Sensory Overload"  Mgsv fx Modulation)
msg_add_fx(SafePlace        "Safe Place"        Mgsf fx Dynamics)
msg_add_fx(Dopamine         "Dopamine"          Mgdp fx Modulation)
msg_add_fx(HappyFlap        "Happy Flap"        Mghf fx Modulation)
msg_add_fx(ThreeAmThoughts  "3AM Thoughts"      Mg3a fx Delay)
msg_add_fx(ZonedOut         "Zoned Out"         Mgzo fx Reverb)
msg_add_fx(NoEyeContact     "No Eye Contact"    Mgne fx Spatial)
msg_add_fx(StimToy          "Stim Toy"          Mgsj synth Drum)
msg_add_fx(SpecialInterest  "Special Interest"  Mgsn synth Sampler)
msg_add_fx(LineThemUp       "Line Them Up"      Mglu synth Synth)
msg_add_fx(Synesthesia      "Synesthesia"       Mgsk synth Synth)
msg_add_fx(BodyDouble       "Body Double"       Mgbd fx Tools)
msg_add_fx(Ezempic          "Ezempic"           Mg0z fx EQ)
msg_add_fx(PuppetStrings    "Puppet Strings"    Mg0p fx Modulation)
msg_add_fx(Copycat          "Copycat"           Mg0c fx Modulation)
msg_add_fx(ChaosGoblin      "Chaos Goblin"      Mg0g fx Modulation)
msg_add_fx(OneFinger        "One Finger"        Mg0f fx Modulation)
msg_add_fx(GroupHug         "Group Hug"         Mg0h fx Modulation)
msg_add_fx(Jitters          "Jitters"           Mg0j fx Modulation)
msg_add_fx(WashingMachine   "Washing Machine"   Mg0w fx Modulation)
msg_add_fx(StaticShock      "Static Shock"      Mg0s fx Distortion)
msg_add_fx(LavaLamp         "Lava Lamp"         Mg0l fx Modulation)
target_link_libraries(SampleLab PRIVATE MsgLab)
target_link_libraries(MSG PRIVATE MsgLab)
target_link_libraries(KeyBuddy PRIVATE MsgLab)
target_link_libraries(FlipIt PRIVATE MsgLab)
target_link_libraries(LyricPad PRIVATE MsgWords)
target_link_libraries(RobotPopstar PRIVATE MsgSounds)
# Every plugin carries the MSG licence and the licences of the parts inside JUCE.
foreach(row IN LISTS MSG_PLUGINS)
    string(REGEX REPLACE "\\|.*" "" plugin "${row}")
    foreach(kind VST3 AU)
        if(TARGET ${plugin}_${kind})
            set(folder "$<GENEX_EVAL:$<TARGET_PROPERTY:${plugin}_${kind},JUCE_PLUGIN_ARTEFACT_FILE>>/Contents/Resources/licenses")
            add_custom_command(TARGET ${plugin}_${kind} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E make_directory "${folder}"
                COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/LICENSE.txt" "${folder}/MSG-LICENCE.txt"
                COMMAND ${CMAKE_COMMAND} -E copy "${CMAKE_SOURCE_DIR}/licenses/JUCE-parts.txt" "${folder}/JUCE-parts.txt")
        endif()
    endforeach()
endforeach()
# Plugins that use more of other people's work carry the whole folder with them.
foreach(plugin SampleLab KeyBuddy FlipIt LyricPad RobotPopstar)
    foreach(kind VST3 AU)
        if(TARGET ${plugin}_${kind})
            add_custom_command(TARGET ${plugin}_${kind} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/licenses"
                        "$<GENEX_EVAL:$<TARGET_PROPERTY:${plugin}_${kind},JUCE_PLUGIN_ARTEFACT_FILE>>/Contents/Resources/licenses")
        endif()
    endforeach()
endforeach()
# Sample Lab carries its models inside the plugin, next to the program itself.
foreach(kind VST3 AU)
    if(TARGET SampleLab_${kind})
        add_custom_command(TARGET SampleLab_${kind} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/assets/models"
                    "$<GENEX_EVAL:$<TARGET_PROPERTY:SampleLab_${kind},JUCE_PLUGIN_ARTEFACT_FILE>>/Contents/Resources/models")
    endif()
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

# The lists for the installers.
set(rows "")
set(deletes "")
foreach(row IN LISTS MSG_PLUGINS)
    string(APPEND rows "${row}\n")
    string(REPLACE "|" ";" parts "${row}")
    list(GET parts 1 product)
    string(APPEND deletes "Type: filesandordirs; Name: \"{commoncf64}\\VST3\\${product}.vst3\"\n")
endforeach()
file(WRITE ${CMAKE_BINARY_DIR}/plugins.txt "${rows}")
file(WRITE ${CMAKE_BINARY_DIR}/delete-old.iss "${deletes}")

# Full plugin tests: runs every preset of every plugin and checks the sound.
if(MSG_BUILD_TESTS)
    juce_add_console_app(MSGTests PRODUCT_NAME "MSGTests")
    target_sources(MSGTests PRIVATE
        tests/MsgTests.cpp
        source/vocal/VocalProcessor.cpp
        source/vocal/VocalEditor.cpp
        source/vocal/KeyFinder.cpp
        source/master/MasterProcessor.cpp
        source/master/MasterEditor.cpp
        source/doubler/DoublerProcessor.cpp
        source/doubler/DoublerEditor.cpp
        source/bass/BassProcessor.cpp
        source/bass/BassEditor.cpp
    )
    target_link_libraries(MSGTests PRIVATE MsgLab MsgShared MsgAssets)

    # Every plugin built on source/fx, one test program for all of them.
    juce_add_console_app(FxTests PRODUCT_NAME "FxTests")
    target_sources(FxTests PRIVATE tests/FxTests.cpp)
    target_link_libraries(FxTests PRIVATE MsgLab MsgWords MsgSounds MsgShared MsgAssets)
endif()
