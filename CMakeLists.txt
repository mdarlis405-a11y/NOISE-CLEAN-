cmake_minimum_required(VERSION 3.22)

# Build universal (Apple Silicon M1/M2/M3 + Intel)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)

project(NOISE_CLEAN VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
if(DEFINED FRISAO_JUCE_PATH)
    add_subdirectory(${FRISAO_JUCE_PATH} JUCE)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# RNNoise (Xiph, licencia BSD) - red neuronal de reduccion de ruido para voz
add_library(rnnoise STATIC
    ThirdParty/rnnoise/src/denoise.c
    ThirdParty/rnnoise/src/rnn.c
    ThirdParty/rnnoise/src/rnn_data.c
    ThirdParty/rnnoise/src/celt_lpc.c
    ThirdParty/rnnoise/src/kiss_fft.c
    ThirdParty/rnnoise/src/pitch.c)
target_include_directories(rnnoise PUBLIC ThirdParty/rnnoise/include PRIVATE ThirdParty/rnnoise/src)
set_target_properties(rnnoise PROPERTIES POSITION_INDEPENDENT_CODE ON C_VISIBILITY_PRESET hidden)
target_compile_options(rnnoise PRIVATE -w -O2)

juce_add_plugin(NOISE_CLEAN
    COMPANY_NAME "FRISAO"
    BUNDLE_ID "com.frisao.noiseclean"
    PLUGIN_MANUFACTURER_CODE Fris
    PLUGIN_CODE NCln
    FORMATS VST3 AU
    PRODUCT_NAME "NOISE CLEAN"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Restoration
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(NOISE_CLEAN PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(NOISE_CLEAN PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(NOISE_CLEAN
    PRIVATE
        rnnoise
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
