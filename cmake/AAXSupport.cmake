# cmake/AAXSupport.cmake
# ──────────────────────────────────────────────────────────────────────────────
# Wires a prebuilt AAX SDK static library into JUCE's expected AAXSDK target.
#
# Prerequisites:
#   1. Download AAX SDK 2.8.0 from Avid developer portal
#   2. Build the SDK:
#        Windows: open AAX_SDK/AAX_SDK.sln in VS 2022, build Release x64
#        macOS:   open AAX_SDK/AAX_SDK.xcodeproj, build Release
#   3. Pass -DAAX_SDK_PATH=/path/to/aax_sdk to cmake
# ──────────────────────────────────────────────────────────────────────────────
message(STATUS "[AAXSupport] AAX_SDK_PATH = ${AAX_SDK_PATH}")
if(TARGET AAXSDK)
    return()   # already defined (e.g. by a parent project)
endif()

# ── Locate the prebuilt library ──────────────────────────────────────────────
if(WIN32)
    # SDK builds to Libs/Debug|Release/Win/
    set(_AAX_LIB_RELEASE "${AAX_SDK_PATH}/Libs/Release/Win/AAXLibrary_x64.lib")
    set(_AAX_LIB_DEBUG   "${AAX_SDK_PATH}/Libs/Debug/Win/AAXLibrary_x64_D.lib")
elseif(APPLE)
    set(_AAX_LIB_RELEASE "${AAX_SDK_PATH}/Libs/Release/Mac/libAAXLibrary_libcpp.a")
    set(_AAX_LIB_DEBUG   "${AAX_SDK_PATH}/Libs/Debug/Mac/libAAXLibrary_libcpp_D.a")
else()
    message(FATAL_ERROR "[AAXSupport] AAX is only supported on Windows and macOS")
endif()

# Fallback: if release lib not found, look for any .lib/.a in Libs/
if(NOT EXISTS "${_AAX_LIB_RELEASE}")
    message(WARNING
        "[AAXSupport] Could not find release AAX library at:\n"
        "  ${_AAX_LIB_RELEASE}\n"
        "Build the SDK first (see cmake/AAXSupport.cmake header for instructions).\n"
        "Falling back to a header-only stub – AAX format will NOT link correctly.")
    add_library(AAXSDK INTERFACE)
    target_include_directories(AAXSDK INTERFACE
        "${AAX_SDK_PATH}/Interfaces"
        "${AAX_SDK_PATH}/Interfaces/ACF")
    return()
endif()

# ── Create the imported static-library target JUCE expects ───────────────────
add_library(AAXSDK STATIC IMPORTED GLOBAL)

set_target_properties(AAXSDK PROPERTIES
    IMPORTED_LOCATION               "${_AAX_LIB_RELEASE}"
    IMPORTED_LOCATION_RELEASE       "${_AAX_LIB_RELEASE}"
    IMPORTED_LOCATION_RELWITHDEBINFO "${_AAX_LIB_RELEASE}"
    INTERFACE_INCLUDE_DIRECTORIES
        "${AAX_SDK_PATH}/Interfaces;${AAX_SDK_PATH}/Interfaces/ACF"
)

# Debug variant (optional – missing debug lib is not fatal)
if(EXISTS "${_AAX_LIB_DEBUG}")
    set_target_properties(AAXSDK PROPERTIES
        IMPORTED_LOCATION_DEBUG "${_AAX_LIB_DEBUG}")
endif()

message(STATUS "[AAXSupport] AAXSDK target configured from: ${_AAX_LIB_RELEASE}")
