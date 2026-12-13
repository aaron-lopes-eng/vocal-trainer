cmake_minimum_required(VERSION 3.22)

project(VocalTrainer VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(VOCAL_TRAINER_BUILD_VST3 "Also build VST3 plugin target alongside Standalone" OFF)
option(VOCAL_TRAINER_BUILD_TESTS "Build unit tests for DSP and scheduling" ON)

include(FetchContent)

FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

set(VOCAL_TRAINER_FORMATS Standalone)
if(VOCAL_TRAINER_BUILD_VST3)
    list(APPEND VOCAL_TRAINER_FORMATS VST3)
endif()

# Core DSP, scheduling, and data models (shared between app/plugin and unit tests)
add_library(VocalTrainerCore STATIC
    src/model/Localization.h
    src/model/Localization.cpp
    src/model/VocalModels.h
    src/model/VocalModels.cpp
    src/model/PresetLibrary.h
    src/model/PresetLibrary.cpp
    src/audio/PitchDetector.h
    src/audio/PitchDetector.cpp
    src/audio/PianoGuideSynth.h
    src/audio/PianoGuideSynth.cpp
    src/audio/ExerciseScheduler.h
    src/audio/ExerciseScheduler.cpp
)

target_include_directories(VocalTrainerCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(VocalTrainerCore PUBLIC
    juce::juce_core
    juce::juce_data_structures
    juce::juce_audio_basics
    juce::juce_dsp
)

target_compile_definitions(VocalTrainerCore PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
)

if(MSVC)
    target_compile_options(VocalTrainerCore PRIVATE /W4 /permissive- /utf-8)
endif()

# Standalone App (and optional VST3 plugin from the exact same codebase)
juce_add_plugin(VocalTrainer
    COMPANY_NAME "VocalTrainer"
    PRODUCT_NAME "Vocal Trainer"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Vtrn
    PLUGIN_CODE Vtr1
    FORMATS ${VOCAL_TRAINER_FORMATS}
)

target_sources(VocalTrainer PRIVATE
    src/audio/VocalTrainerProcessor.h
    src/audio/VocalTrainerProcessor.cpp
    src/ui/Theme.h
    src/ui/TopMeterBar.h
    src/ui/TopMeterBar.cpp
    src/ui/PitchGraphComponent.h
    src/ui/PitchGraphComponent.cpp
    src/ui/RoutineSidebar.h
    src/ui/RoutineSidebar.cpp
    src/ui/ControlDeck.h
    src/ui/ControlDeck.cpp
    src/ui/ExerciseEditorComponent.h
    src/ui/ExerciseEditorComponent.cpp
    src/ui/VocalTrainerEditor.h
    src/ui/VocalTrainerEditor.cpp
)

target_compile_definitions(VocalTrainer PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_USE_WINRT_MIDI=0
    JUCE_WASAPI=1
    JUCE_DIRECTSOUND=1
)

target_link_libraries(VocalTrainer PRIVATE
    VocalTrainerCore
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_gui_basics
    juce::juce_gui_extra
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

if(MSVC)
    target_compile_options(VocalTrainer PRIVATE /utf-8)
endif()

if(VOCAL_TRAINER_BUILD_TESTS)
    enable_testing()
    add_executable(VocalTrainerTests
        tests/VocalTrainerTests.cpp
    )
    target_link_libraries(VocalTrainerTests PRIVATE
        VocalTrainerCore
    )
    if(MSVC)
        target_compile_options(VocalTrainerTests PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_test(NAME VocalTrainerTests COMMAND VocalTrainerTests)
endif()
