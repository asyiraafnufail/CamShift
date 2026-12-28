cmake_minimum_required(VERSION 3.22)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

project(CamShift VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CAMSHIFT_COPY_VST3 "Copy VST3 to Common Files after build (requires Admin)" OFF)

include(FetchContent)

FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.18-security
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    signalsmith_stretch
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git
    GIT_TAG 1.4.0
    GIT_SHALLOW TRUE
)

FetchContent_Declare(
    signalsmith-linear
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/linear.git
    GIT_TAG 0.6.4
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(juce signalsmith-linear)
FetchContent_MakeAvailable(signalsmith_stretch)

add_library(signalsmith_stretch_headers INTERFACE)
target_include_directories(signalsmith_stretch_headers INTERFACE "${signalsmith_stretch_SOURCE_DIR}")
target_link_libraries(signalsmith_stretch_headers INTERFACE signalsmith-linear)

juce_add_plugin(CamShift
    COMPANY_NAME "CamShift"
    PLUGIN_MANUFACTURER_CODE CmSh
    PLUGIN_CODE CmS1
    FORMATS VST3 Standalone
    PRODUCT_NAME "CamShift"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${CAMSHIFT_COPY_VST3}
    VST3_CATEGORIES "Fx" "Pitch Shift" "Analyzer"
)

target_sources(CamShift PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Engine/CamelotMap.h
    Source/Engine/KeyDetector.cpp
    Source/Engine/KeyDetector.h
    Source/UI/CamShiftLookAndFeel.h
    Source/UI/HintBar.h
    Source/UI/WaveformView.cpp
    Source/UI/WaveformView.h
)

target_compile_definitions(CamShift PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1
)

target_link_libraries(CamShift PRIVATE
    signalsmith_stretch_headers
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)

enable_testing()

add_executable(CamShiftDspTests
    Tests/DspTests.cpp
    Source/Engine/KeyDetector.cpp
    Source/Engine/KeyDetector.h
    Source/Engine/CamelotMap.h
)
target_include_directories(CamShiftDspTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
target_compile_definitions(CamShiftDspTests PRIVATE JUCE_USE_MP3AUDIOFORMAT=1)
target_link_libraries(CamShiftDspTests PRIVATE juce::juce_dsp juce::juce_audio_formats juce::juce_audio_basics juce::juce_core)
add_test(NAME CamShiftDspTests COMMAND CamShiftDspTests)
