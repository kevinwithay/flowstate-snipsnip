cmake_minimum_required(VERSION 3.22)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" SNIP_VERSION_RAW)
list(GET SNIP_VERSION_RAW 0 SNIP_VERSION)
string(STRIP "${SNIP_VERSION}" SNIP_VERSION)

project(SNIPSNIP VERSION ${SNIP_VERSION} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- JUCE ------------------------------------------------------------------
# A checkout beside the app wins. Otherwise walk up from this folder and reuse
# a sibling stressor JUCE, the same way the Black Wan app does, so the project
# can live at any depth inside Flowstate Core without a hard-coded path.
if (NOT DEFINED JUCE_PATH)
    if (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
        set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
    else ()
        set(_juce_search "${CMAKE_CURRENT_SOURCE_DIR}")
        foreach (_i RANGE 1 4)
            get_filename_component(_juce_search "${_juce_search}" DIRECTORY)
            if (EXISTS "${_juce_search}/stressor/JUCE/CMakeLists.txt")
                set(JUCE_PATH "${_juce_search}/stressor/JUCE")
                break ()
            endif ()
        endforeach ()
        unset(_juce_search)
    endif ()
endif ()

if (NOT JUCE_PATH)
    message(FATAL_ERROR
        "JUCE not found. Clone JUCE into ${CMAKE_CURRENT_SOURCE_DIR}/JUCE, "
        "keep a sibling stressor checkout, or pass -DJUCE_PATH=/path/to/JUCE.")
endif ()

add_subdirectory(${JUCE_PATH} JUCE)

# --- embedded house font ----------------------------------------------------
juce_add_binary_data(SnipSnipData
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ArchivoBlack-Regular.ttf"
)

# --- plugin -----------------------------------------------------------------
juce_add_plugin(SNIPSNIP
    PLUGIN_MANUFACTURER_CODE FlSt
    PLUGIN_CODE             Snip
    FORMATS                 AU VST3 Standalone
    PRODUCT_NAME            "SNIPSNIP"
    COMPANY_NAME            "Flowstate Core"
    BUNDLE_ID               com.flowstatedotcore.snipsnip
    ICON_BIG                "${CMAKE_CURRENT_SOURCE_DIR}/Resources/snipsnip_icon.png"
    ICON_SMALL              "${CMAKE_CURRENT_SOURCE_DIR}/Resources/snipsnip_icon_512.png"
    DESCRIPTION             "Flowstate Core: SNIPSNIP - mastering peak cutter (clip, limit, hybrid)"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES         Fx
)

target_sources(SNIPSNIP PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/UI/Branding.cpp
    Source/UI/LookAndFeel.cpp
    Source/UI/Widgets.cpp
)

target_include_directories(SNIPSNIP PRIVATE Source)

target_compile_definitions(SNIPSNIP PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0
)

target_link_libraries(SNIPSNIP
    PRIVATE
        SnipSnipData
        juce::juce_audio_utils
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
)

# Offscreen smoke test + UI renderer (macOS only). Renders the faceplate to a PNG
# and exercises the DSP across every mode and oversampling factor without a DAW.
if (APPLE)
    add_executable(SNIPSNIPPreview
        Test/PreviewMain.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/UI/Branding.cpp
        Source/UI/LookAndFeel.cpp
        Source/UI/Widgets.cpp
    )

    target_include_directories(SNIPSNIPPreview PRIVATE Source)

    target_compile_definitions(SNIPSNIPPreview PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=0
        JucePlugin_VersionString="${SNIP_VERSION}"
        JucePlugin_CompanyName="Flowstate Core"
    )

    target_link_libraries(SNIPSNIPPreview PRIVATE
        SnipSnipData
        juce::juce_audio_utils
        juce::juce_gui_extra
        juce::juce_dsp
    )
endif()
