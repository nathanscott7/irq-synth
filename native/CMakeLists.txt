cmake_minimum_required(VERSION 3.22)

project(IRQSynth VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment target")
endif()

option(IRQ_BUILD_PLUGIN "Build JUCE Standalone + AU + VST3 (+ AUv3 on macOS)" ON)
option(IRQ_BUILD_TESTS  "Build standalone C++20 DSP unit tests" ON)
option(IRQ_BUILD_AUV3   "Include AUv3 macOS app extension format" ON)

# ==============================================================================
# 1. Pure C++20 DSP Unit Test Suite (zero JUCE dependency)
# ==============================================================================
if(IRQ_BUILD_TESTS)
    enable_testing()
    add_executable(irq_dsp_tests tests/irq_dsp_tests.cpp)
    target_include_directories(irq_dsp_tests PRIVATE Source)
    if(MSVC)
        target_compile_options(irq_dsp_tests PRIVATE /W4)
    else()
        target_compile_options(irq_dsp_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME irq_dsp_tests COMMAND irq_dsp_tests)
endif()

# ==============================================================================
# 2. Native JUCE 8 Standalone App + AU / VST3 / AUv3 Plugins
# ==============================================================================
if(IRQ_BUILD_PLUGIN)
    include(FetchContent)

    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.18-security
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(JUCE)

    if(APPLE)
        set(IRQ_FORMATS Standalone AU VST3)
        if(IRQ_BUILD_AUV3)
            list(APPEND IRQ_FORMATS AUv3)
        endif()
    else()
        set(IRQ_FORMATS Standalone VST3)
    endif()

    juce_add_plugin(IRQ
        COMPANY_NAME "IRQ Audio"
        BUNDLE_ID "com.irqaudio.irqsynth"
        IS_SYNTH TRUE
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE Irqa
        PLUGIN_CODE Irq1
        FORMATS ${IRQ_FORMATS}
        PRODUCT_NAME "IRQ"
        AU_MAIN_TYPE kAudioUnitType_MusicDevice
        VST3_CATEGORIES Instrument Synth
    )

    target_sources(IRQ PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/dsp/IrqTuning.h
        Source/dsp/IrqRoms.h
        Source/dsp/IrqEngineMeta.h
        Source/dsp/IrqEngines.h
        Source/dsp/IrqSynthCore.h
        Source/ui/IrqLookAndFeel.h
        Source/ui/IrqVisualizer.h
        Source/ui/IrqKeyboard.h
    )

    target_include_directories(IRQ PRIVATE Source)

    target_compile_definitions(IRQ PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_MODAL_LOOPS_PERMITTED=0
        DONT_SET_USING_JUCE_NAMESPACE=1
    )

    target_link_libraries(IRQ PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
    )
endif()
