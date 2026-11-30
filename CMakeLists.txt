cmake_minimum_required(VERSION 3.22)

# runtime estatico no Windows (nao precisa instalar o VC++ Redistributable)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(VariMu6SK7 VERSION 1.1.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.9
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(VariMu6SK7
    COMPANY_NAME               "VariMuLab"
    PLUGIN_MANUFACTURER_CODE   Vmlb
    PLUGIN_CODE                Vm6k
    FORMATS                    VST3
    PRODUCT_NAME               "Vari-Mu 6SK7"
    IS_SYNTH                   FALSE
    NEEDS_MIDI_INPUT           FALSE
    NEEDS_MIDI_OUTPUT          FALSE
    COPY_PLUGIN_AFTER_BUILD    FALSE
    VST3_CATEGORIES            Fx Dynamics)

target_sources(VariMu6SK7 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(VariMu6SK7 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(VariMu6SK7
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# --- teste offline opcional: cmake -DVARIMU_BUILD_TESTS=ON ----------------------
option(VARIMU_BUILD_TESTS "Compila testes offline" OFF)
if(VARIMU_BUILD_TESTS)
    add_executable(proc_test test/proc_test.cpp)
    target_include_directories(proc_test PRIVATE Source)
    target_link_libraries(proc_test PRIVATE VariMu6SK7
        juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    add_executable(freq_test test/freq_test.cpp)
    target_include_directories(freq_test PRIVATE Source)
    target_link_libraries(freq_test PRIVATE VariMu6SK7
        juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
    add_executable(fast_attack_test test/fast_attack_test.cpp)
    target_include_directories(fast_attack_test PRIVATE Source)
    add_executable(ba6a_spec_test test/ba6a_spec_test.cpp)
    target_include_directories(ba6a_spec_test PRIVATE Source)
    add_executable(snapshot test/snapshot.cpp)
    target_include_directories(snapshot PRIVATE Source)
    target_link_libraries(snapshot PRIVATE VariMu6SK7
        juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
