cmake_minimum_required(VERSION 3.22)

project(Scrape VERSION 0.1.0)

if(APPLE)
    enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: lokaler Pfad (-DJUCE_PATH=...) oder automatischer Download
if(DEFINED JUCE_PATH)
    add_subdirectory(${JUCE_PATH} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Scrape
    COMPANY_NAME "Dani Koenig"
    BUNDLE_ID "ch.danikoenig.scrape"
    PLUGIN_MANUFACTURER_CODE Dkng
    PLUGIN_CODE Scr1
    FORMATS VST3 AU Standalone
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    PRODUCT_NAME "Scrape"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    NEEDS_WEB_BROWSER TRUE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Sampler
    PLIST_TO_MERGE "<plist><dict><key>NSAudioCaptureUsageDescription</key><string>Scrape records the sound of the web page you are browsing inside the plugin.</string></dict></plist>")

target_sources(Scrape PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/WaveformView.cpp
    Source/Recorder.cpp
    Source/BrowserPanel.cpp
    Source/Look.cpp
    Source/PitchDetector.cpp)

if(APPLE)
    target_sources(Scrape PRIVATE Source/ProcessTap.mm)
    set_source_files_properties(Source/ProcessTap.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
else()
    target_sources(Scrape PRIVATE Source/ProcessTapStub.cpp)
endif()

target_compile_definitions(Scrape PUBLIC
    JUCE_WEB_BROWSER=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Scrape
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(APPLE)
    target_link_libraries(Scrape PRIVATE "-framework CoreAudio" "-framework AudioToolbox" "-framework Foundation")
endif()
