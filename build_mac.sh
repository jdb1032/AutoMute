#!/usr/bin/env bash
#===============================================================================
# build_mac.sh – AutoMute  |  macOS build script
#
# Usage:
#   ./build_mac.sh                              (VST3 + AU + Standalone)
#   ./build_mac.sh --aax /path/to/aax_sdk       (+ AAX)
#   ./build_mac.sh --config Debug               (Debug build, default Release)
#   ./build_mac.sh --aax /path/to/aax_sdk --config Debug
#
# Prerequisites:
#   • Xcode 14+ with Command Line Tools   (xcode-select --install)
#   • CMake 3.22+                         (brew install cmake)
#   • Git                                 (brew install git)
#   • AAX SDK 2.8.0 prebuilt (optional;   see cmake/AAXSupport.cmake)
#===============================================================================
set -euo pipefail

# ── Defaults ──────────────────────────────────────────────────────────────────
BUILD_CONFIG="Release"
AAX_SDK_PATH=""
BUILD_DIR="build_mac"

# ── Parse arguments ───────────────────────────────────────────────────────────
while [[ $# -gt 0 ]]; do
    case $1 in
        --aax)    AAX_SDK_PATH="$2"; shift 2 ;;
        --config) BUILD_CONFIG="$2"; shift 2 ;;
        --help)
            echo ""
            echo " Usage: ./build_mac.sh [options]"
            echo ""
            echo " Options:"
            echo "   --aax <path>      Path to root of AAX SDK 2.8.0 tree"
            echo "   --config <cfg>    CMake build config: Release (default) or Debug"
            echo "   --help            Show this help"
            echo ""
            exit 0 ;;
        *) shift ;;
    esac
done

echo ""
echo "  ╔══════════════════════════════════════════╗"
echo "  ║   AutoMute  –  macOS Build Script     ║"
echo "  ╚══════════════════════════════════════════╝"
echo ""
echo "  Config  : ${BUILD_CONFIG}"
echo "  Build   : ${BUILD_DIR}/"
if [[ -n "${AAX_SDK_PATH}" ]]; then
    echo "  AAX SDK : ${AAX_SDK_PATH}"
else
    echo "  AAX SDK : [not set – building VST3 + AU + Standalone only]"
fi
echo ""

# ── Sanity checks ─────────────────────────────────────────────────────────────
if ! command -v cmake &>/dev/null; then
    echo "[ERROR] CMake not found. Install via: brew install cmake"
    exit 1
fi

if ! xcode-select -p &>/dev/null; then
    echo "[ERROR] Xcode Command Line Tools not installed."
    echo "        Run: xcode-select --install"
    exit 1
fi

if [[ -n "${AAX_SDK_PATH}" && ! -f "${AAX_SDK_PATH}/Interfaces/AAX.h" ]]; then
    echo "[WARNING] AAX SDK not found at: ${AAX_SDK_PATH}"
    echo "          Expected: ${AAX_SDK_PATH}/Interfaces/AAX.h"
    echo "          Continuing without AAX..."
    AAX_SDK_PATH=""
fi

# ── CMake configure ───────────────────────────────────────────────────────────
echo "[1/3] Configuring..."
echo ""

CMAKE_ARGS=(-S . -B "${BUILD_DIR}" -G Xcode)

if [[ -n "${AAX_SDK_PATH}" ]]; then
    CMAKE_ARGS+=(-DAAX_SDK_PATH="${AAX_SDK_PATH}")
fi

cmake "${CMAKE_ARGS[@]}"

# ── CMake build ───────────────────────────────────────────────────────────────
echo ""
echo "[2/3] Building (${BUILD_CONFIG})..."
echo ""

# Parallel jobs: use all available cores
CORES=$(sysctl -n hw.logicalcpu 2>/dev/null || echo 4)
cmake --build "${BUILD_DIR}" --config "${BUILD_CONFIG}" --parallel "${CORES}"

# ── Output summary ────────────────────────────────────────────────────────────
echo ""
echo "[3/3] Build complete!"
echo ""
echo "  Output locations:"
echo ""

ARTIFACTS_BASE="${BUILD_DIR}/AutoMute_artefacts/${BUILD_CONFIG}"

show_artifact () {
    local label="$1"
    local path="$2"
    if [[ -e "${path}" ]]; then
        echo "    ${label} :  ${path}"
    else
        echo "    ${label} :  [not found – check build output]"
    fi
}

show_artifact "VST3" "${ARTIFACTS_BASE}/VST3/AutoMute.vst3"
show_artifact "AU  " "${ARTIFACTS_BASE}/AU/AutoMute.component"
show_artifact "SA  " "${ARTIFACTS_BASE}/Standalone/AutoMute.app"

if [[ -n "${AAX_SDK_PATH}" ]]; then
    show_artifact "AAX " "${ARTIFACTS_BASE}/AAX/AutoMute.aaxplugin"
fi

echo ""
echo "  To install:"
echo "    VST3  → ~/Library/Audio/Plug-Ins/VST3/"
echo "    AU    → ~/Library/Audio/Plug-Ins/Components/"
echo "    AAX   → /Library/Application Support/Avid/Audio/Plug-Ins/"
echo ""
echo "  Then rescan plugins in your DAW."
echo ""
