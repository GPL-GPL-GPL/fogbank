cmake_minimum_required(VERSION 3.22)
project(Fogbank VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(libs/JUCE)

juce_add_plugin(Fogbank
    COMPANY_NAME "Gabe Box"
    BUNDLE_ID com.gabebox.fogbank
    PLUGIN_MANUFACTURER_CODE Gbbx
    PLUGIN_CODE Fgbk
    FORMATS VST3 Standalone
    PRODUCT_NAME "Boxworks"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth)

set(FOG_COMMON_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Params.cpp
    Source/Engine/CombSection.cpp
    Source/Engine/Voice.cpp
    Source/Engine/SynthEngine.cpp
    Source/FX/EnsembleChorus.cpp
    Source/FX/FXChain.cpp
    Source/Presets/FactoryPresets.cpp
    Source/Presets/PresetManager.cpp
    Source/GUI/FogLookAndFeel.cpp
    Source/GUI/FogVisualizer.cpp
    Source/Shared/Widgets.cpp
    Source/Host/HostParams.cpp
    Source/Engines/Undertow/UndertowParams.cpp
    Source/Engines/Undertow/UndertowEngine.cpp
    Source/Engines/Undertow/UndertowPanel.cpp
    Source/Engines/Undertow/Engine/WavetableBank.cpp
    Source/Engines/Undertow/Engine/BassVoice.cpp
    Source/Engines/Undertow/FX/StereoDelay.cpp
    Source/Engines/Undertow/FX/BassFXChain.cpp
    Source/Shared/LfoShaper/LfoEditorComponent.cpp)

target_sources(Fogbank PRIVATE ${FOG_COMMON_SOURCES})

target_include_directories(Fogbank PRIVATE Source)

# This project is licensed AGPLv3 (JUCE community license terms), which permits
# disabling the splash screen.
target_compile_definitions(Fogbank PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Fogbank
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline stress harness: renders every preset at extreme settings and asserts
# no NaN/Inf and a sane ceiling. Not part of the plugin.
juce_add_console_app(FogbankStress PRODUCT_NAME "FogbankStress")
target_sources(FogbankStress PRIVATE
    Tests/StressMain.cpp
    ${FOG_COMMON_SOURCES})
target_include_directories(FogbankStress PRIVATE Source)
target_compile_definitions(FogbankStress PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(FogbankStress PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

# Offline bench passes (plan step S10): alias sweep, legato hammering, sub
# null / side-energy, one-shot LFO hold. Hard thresholds; exit 0 = pass.
juce_add_console_app(FogbankBench PRODUCT_NAME "FogbankBench")
target_sources(FogbankBench PRIVATE
    Tests/BenchMain.cpp
    ${FOG_COMMON_SOURCES})
target_include_directories(FogbankBench PRIVATE Source)
target_compile_definitions(FogbankBench PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(FogbankBench PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
