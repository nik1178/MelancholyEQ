cmake_minimum_required(VERSION 3.22)

project(MelancholyEQ VERSION 0.1.0)

add_subdirectory(JUCE)

juce_add_plugin(MelancholyEQ
    COMPANY_NAME "Nik Jenic"
    PLUGIN_MANUFACTURER_CODE Njen
    PLUGIN_CODE Meq1
    FORMATS VST3 Standalone
    PRODUCT_NAME "Melancholy EQ")

target_sources(MelancholyEQ
    PRIVATE
        Source/Band.cpp
        Source/PluginEditor.cpp
        Source/PluginProcessor.cpp)

target_compile_definitions(MelancholyEQ
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MelancholyEQ
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)