cmake_minimum_required(VERSION 3.22)

# ── IMPORTANT: 'C' must be listed alongside 'CXX' ────────────────────────────
# JUCE 8 internally uses CMake's C-language toolchain for some of its generated
# assembly/object targets.  Without 'C' in the LANGUAGES list, CMake does not
# populate CMAKE_C_COMPILE_OBJECT, causing the configure-time error:
#
#   "Error required internal CMake variable not set:
#    CMAKE_C_COMPILE_OBJECT"
#
# This is a JUCE 8 requirement that did not exist in JUCE 7.
project(AutoMute VERSION 1.0.0 LANGUAGES C CXX)

# ── Language standard ────────────────────────────────────────────────────────
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ── MSVC Runtime ─────────────────────────────────────────────────────────────
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ── JUCE (local subdirectory) ────────────────────────────────────────────────
# Clone JUCE 8 once into the project root:
#   git clone --depth 1 --branch 8.0.0 https://github.com/juce-framework/JUCE.git
#
# If you already have a JUCE 8.x folder present, just make sure it is named JUCE.
# JUCE 7 will NOT work here – juce::Font(juce::FontOptions{}) requires JUCE 8.
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    message(FATAL_ERROR
        "\n[AutoMute] JUCE folder not found at:\n"
        "  ${CMAKE_CURRENT_SOURCE_DIR}/JUCE\n\n"
        "Clone JUCE 8 with:\n"
        "  git clone --depth 1 --branch 8.0.0 "
        "https://github.com/juce-framework/JUCE.git\n")
endif()

add_subdirectory(JUCE)

# ── Plugin formats ───────────────────────────────────────────────────────────
# Add STANDALONE HERE if needed
set(PLUGIN_FORMATS VST3)

if(APPLE)
    list(APPEND PLUGIN_FORMATS AU AUv3)
endif()

# AAX – pass -DAAX_SDK_PATH=/path/to/aax_sdk on the cmake command line
set(AAX_SDK_PATH "" CACHE PATH "Root of the Avid AAX SDK 2.8.0 tree")

if(AAX_SDK_PATH AND EXISTS "${AAX_SDK_PATH}/Interfaces/AAX.h")
    message(STATUS "[AutoMute] AAX SDK found: ${AAX_SDK_PATH}")
    list(APPEND PLUGIN_FORMATS AAX)
    include(cmake/AAXSupport.cmake)
elseif(AAX_SDK_PATH)
    message(WARNING
        "[AutoMute] AAX_SDK_PATH set but Interfaces/AAX.h not found – AAX skipped.\n"
        "Build the SDK first (see cmake/AAXSupport.cmake).")
else()
    message(STATUS "[AutoMute] AAX_SDK_PATH not set – building VST3/AU/Standalone only")
endif()

message(STATUS "[AutoMute] Building formats: ${PLUGIN_FORMATS}")

# ── Plugin target ────────────────────────────────────────────────────────────
juce_add_plugin(AutoMute
    # Identity
    VERSION                     1.0.0
    COMPANY_NAME                "1032 Studios"
    COMPANY_WEBSITE             "https://1032Studios.com"
    COMPANY_EMAIL               "info@1032Studios.com"
    PLUGIN_MANUFACTURER_CODE    Ycmp    # 4 printable ASCII chars – unique to your company
    PLUGIN_CODE                 AMut    # 4 printable ASCII chars – unique to this plugin

    # Formats
    FORMATS                     ${PLUGIN_FORMATS}
    PRODUCT_NAME                "AutoMute"
    DESCRIPTION                 "Transport-aware mute gate with HPF/LPF filters"

    # Capabilities
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE

    # AU metadata (macOS only)
    AU_MAIN_TYPE                kAudioUnitType_Effect
    AU_SANDBOX_SAFE             TRUE

    # Set TRUE to auto-copy the built plugin to the system VST3/AU folder
    COPY_PLUGIN_AFTER_BUILD     FALSE
)

# ── JuceHeader.h generation ──────────────────────────────────────────────────
# REQUIRED – writes JuceHeader.h into the build tree and adds it to the
# AutoMute target's include path.  Without this call, every source file that
# does #include <JuceHeader.h> fails with C1083.
juce_generate_juce_header(AutoMute)

# ── Sources ──────────────────────────────────────────────────────────────────
target_sources(AutoMute PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

# ── Compile definitions ───────────────────────────────────────────────────────
target_compile_definitions(AutoMute
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
)

# ── Link libraries ────────────────────────────────────────────────────────────
target_link_libraries(AutoMute
    PRIVATE
        juce::juce_audio_utils   # AudioProcessor, AudioProcessorEditor, APVTS
        juce::juce_dsp           # StateVariableTPTFilter, SmoothedValue
        juce::juce_gui_extra     # Additional GUI helpers
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
