# AutoMute

> **Transport-aware mute gate with HPF / LPF input filters**  
> Replicates the core behaviour of SoundRadix AutoMute, extended with a configurable filter section.

---

## Table of Contents

1. [What It Does](#1-what-it-does)  
2. [Plugin Formats & Targets](#2-plugin-formats--targets)  
3. [Project Structure](#3-project-structure)  
4. [Architecture Overview](#4-architecture-overview)  
5. [Prerequisites](#5-prerequisites)  
6. [Windows Build (Primary)](#6-windows-build-primary)  
7. [macOS Build](#7-macos-build)  
8. [AAX SDK Setup](#8-aax-sdk-setup)  
9. [Parameters Reference](#9-parameters-reference)  
10. [Transport Mode Truth Tables](#10-transport-mode-truth-tables)  
11. [DSP Signal Chain](#11-dsp-signal-chain)  
12. [Host Compatibility Notes](#12-host-compatibility-notes)  
13. [Troubleshooting](#13-troubleshooting)  
14. [Code Style](#14-code-style)  
15. [Licence](#15-licence)

---

## 1. What It Does

AutoMute monitors the DAW transport state and controls channel gain accordingly:

| Event | Default Behaviour |
|-------|-------------------|
| DAW **Stopped** | Audio **passes** (Open) |
| DAW **Playing** | Audio **muted** |
| DAW **Recording** | Audio **muted** |

This is the classic AutoMute pattern: a talkback mic channel stays live while the engineer talks during playback gaps, and automatically silences itself when the session rolls.

**Extended features (beyond the original):**

- **High-pass filter** (20 Hz – 2 kHz, 12 or 24 dB/oct) — removes low-end rumble from talkback mics
- **Low-pass filter** (1 kHz – 20 kHz, 12 or 24 dB/oct) — tames harshness
- Both filters are **always active**, independent of mute state
- **3 transport modes** for different workflows (see §10)
- **Momentary talkback override** — hold the centre button to invert the current state

---

## 2. Plugin Formats & Targets

| Format | Windows | macOS |
|--------|---------|-------|
| VST3 | ✅ Primary | ✅ |
| Standalone | ✅ | ✅ |
| AU / AUv3 | — | ✅ |
| AAX | ✅ (optional) | ✅ (optional) |

AAX requires the Avid AAX SDK 2.8.0 (see §8). It is optional; the build succeeds without it.

---

## 3. Project Structure

```
AutoMute/
├── CMakeLists.txt              Root CMake configuration
├── cmake/
│   └── AAXSupport.cmake        Wires the prebuilt AAX static library
├── Source/
│   ├── PluginDefines.h         Compile-time constants, parameter IDs, version
│   ├── PluginProcessor.h/.cpp  Audio processor (DSP, transport, state machine)
│   └── PluginEditor.h/.cpp     UI (StateButton, ModeButton, LookAndFeel, layout)
├── build_win.bat               One-command Windows configure + build
├── build_mac.sh                One-command macOS configure + build
├── .clang-format               Code formatting rules (JUCE style)
├── .gitignore
└── README.md
```

---

## 4. Architecture Overview

```
┌──────────────────────────────────────────────────────────────────┐
│                       Audio Thread (processBlock)                │
│                                                                  │
│  Host PlayHead                                                   │
│  PositionInfo  ──►  calculateMutedState()  ──►  shouldMute       │
│                          │                          │            │
│                    TransportMode param        talkback atomic    │
│                          │                          │            │
│                          └──────────┬───────────────┘            │
│                                     ▼                            │
│                              gainSmoother                        │
│                           (10 ms linear ramp)                    │
│                                     │                            │
│  Input ──► HPF1 ──►[HPF2]──► LPF1 ──►[LPF2]──► gain ──► Output │
│              └── always active, independent of mute ──┘          │
│                                                                  │
└──────────────────────────────────────────────────────────────────┘

┌──────────────────────────────────────────────────────────────────┐
│                      UI Thread (30 Hz timer)                     │
│                                                                  │
│  polls currentlyMuted atomic  ──►  StateButton colour / text     │
│  polls mode APVTS param       ──►  ModeButton selected state     │
│  polls HPF/LPF APVTS params   ──►  value labels under knobs      │
│                                                                  │
│  User clicks StateButton  ──►  sets talkbackActive atomic        │
│  User clicks ModeButton   ──►  writes AudioParameterChoice       │
│  User moves HPF/LPF knob  ──►  APVTS SliderAttachment writes     │
└──────────────────────────────────────────────────────────────────┘
```

**Thread safety strategy:**

- `talkbackActive` — `std::atomic<bool>`, set on UI thread, read on audio thread
- `currentlyMuted`  — `std::atomic<bool>`, written on audio thread, polled by UI timer
- APVTS parameters  — JUCE's own atomic parameter store; safe across threads
- No locks, no allocations in `processBlock`

---

## 5. Prerequisites

### Windows

| Tool | Version | Notes |
|------|---------|-------|
| Visual Studio 2022 | 17.x | "Desktop development with C++" workload required |
| CMake | 3.22+ | [cmake.org/download](https://cmake.org/download/) – tick "Add to PATH" |
| Git | Any | Required for JUCE FetchContent on first configure |
| AAX SDK | 2.8.0 | Optional (see §8) |

### macOS

| Tool | Version | Notes |
|------|---------|-------|
| Xcode | 14+ | Install from Mac App Store |
| Xcode CLI tools | Any | `xcode-select --install` |
| CMake | 3.22+ | `brew install cmake` |
| Git | Any | Ships with Xcode CLI tools |
| AAX SDK | 2.8.0 | Optional (see §8) |

> **RAM / Disk:** JUCE is ~500 MB. Allow 2 GB for the build directory.

---

## 6. Windows Build (Primary)

### Quick start (VST3 only)

```bat
git clone https://github.com/yourorg/AutoMute.git
cd AutoMute
build_win.bat
```

The script will:
1. Run `cmake -S . -B build_win -G "Visual Studio 17 2022" -A x64`
2. On first run, CMake downloads JUCE 7.0.9 via FetchContent (requires internet)
3. Build all targets in Release configuration

Output:
```
build_win\AutoMute_artefacts\Release\VST3\AutoMute.vst3
build_win\AutoMute_artefacts\Release\Standalone\AutoMute.exe
```

### With AAX

```bat
build_win.bat --aax "C:\SDKs\AAX_SDK"
```

### Debug build

```bat
build_win.bat --config Debug
```

### Manual CMake (advanced)

```bat
cmake -S . -B build_win ^
      -G "Visual Studio 17 2022" -A x64 ^
      -DAAX_SDK_PATH="C:\SDKs\AAX_SDK"

cmake --build build_win --config Release --parallel
```

### Installing the VST3

Copy `AutoMute.vst3` (the whole folder) to:
```
C:\Program Files\Common Files\VST3\
```
Then rescan plugins in your DAW.

---

## 7. macOS Build

### Quick start

```bash
git clone https://github.com/yourorg/AutoMute.git
cd AutoMute
chmod +x build_mac.sh
./build_mac.sh
```

Output:
```
build_mac/AutoMute_artefacts/Release/VST3/AutoMute.vst3
build_mac/AutoMute_artefacts/Release/AU/AutoMute.component
build_mac/AutoMute_artefacts/Release/Standalone/AutoMute.app
```

### With AAX

```bash
./build_mac.sh --aax /path/to/AAX_SDK
```

### Installing

```bash
# AU (required for Logic, GarageBand, MainStage)
cp -r "build_mac/AutoMute_artefacts/Release/AU/AutoMute.component" \
      ~/Library/Audio/Plug-Ins/Components/

# VST3
cp -r "build_mac/AutoMute_artefacts/Release/VST3/AutoMute.vst3" \
      ~/Library/Audio/Plug-Ins/VST3/

# AAX (requires admin; Avid verifies code signature in production)
sudo cp -r "build_mac/AutoMute_artefacts/Release/AAX/AutoMute.aaxplugin" \
           "/Library/Application Support/Avid/Audio/Plug-Ins/"
```

> **AU validation:** Run `auval -v aufx Mmtc Ycmp` after installing.  
> Replace `Mmtc` / `Ycmp` with your `PLUGIN_CODE` / `PLUGIN_MANUFACTURER_CODE`.

---

## 8. AAX SDK Setup

AAX (Pro Tools) requires Avid's proprietary SDK. It is not included in this repo.

### Step 1 – Download

Register as an Avid developer and download **AAX SDK 2.8.0** from:  
https://developer.avid.com/

### Step 2 – Build the SDK

**Windows (Visual Studio 2022):**
1. Open `<AAX_SDK>\AAX_SDK.sln`
2. Set configuration to **Release | x64**
3. Build the solution
4. Verify: `<AAX_SDK>\Libs\Release\Win\AAXLibrary_x64.lib` exists

**macOS (Xcode 14+):**
1. Open `<AAX_SDK>\AAX_SDK.xcodeproj`
2. Select scheme **AAXLibrary_libcpp**, configuration **Release**
3. Build
4. Verify: `<AAX_SDK>\Libs\Release\Mac\libAAXLibrary_libcpp.a` exists

### Step 3 – Pass the path to CMake

```bat
:: Windows
build_win.bat --aax "C:\SDKs\AAX_SDK_2.8.0"

# macOS
./build_mac.sh --aax ~/SDKs/AAX_SDK_2.8.0
```

Or directly:
```
-DAAX_SDK_PATH=/path/to/AAX_SDK_2.8.0
```

### Step 4 – Code signing (distribution only)

Pro Tools 2023+ requires AAX plugins to be **digitally signed** with an Avid-issued certificate.  
Development/testing builds run unsigned in **Pro Tools | First** or with the **PACE developer override**.  
For production, contact Avid for their signing service.

---

## 9. Parameters Reference

| Parameter ID | Type | Range | Default | Unit |
|---|---|---|---|---|
| `mode` | Choice | 0–2 | 0 (Playback) | — |
| `hpf_freq` | Float | 20–2000 | 80 | Hz |
| `lpf_freq` | Float | 1000–20000 | 18000 | Hz |
| `filter_slope` | Choice | 0–1 | 0 (12 dB/oct) | — |

All parameters are automatable and saved with the session.  
Parameter IDs are stable — changing them would break existing presets.

---

## 10. Transport Mode Truth Tables

### Mode 0: Playback (default)
> Classic AutoMute — talkback mic open during playback gaps.

| Transport State | Output |
|---|---|
| Stopped | **Open** |
| Playing | Muted |
| Recording | Muted |

### Mode 1: Record
> Review takes with headphones while keeping talkback live; only mutes when recording.

| Transport State | Output |
|---|---|
| Stopped | **Open** |
| Playing | **Open** |
| Recording | Muted |

### Mode 2: Inverse
> Mutes an FX tail or reverb return when the transport is idle.

| Transport State | Output |
|---|---|
| Stopped | Muted |
| Playing | **Open** |
| Recording | **Open** |

---

## 11. DSP Signal Chain

```
Input samples
    │
    ▼
HPF (StateVariableTPTFilter – highpass)
    │  Cutoff: hpf_freq param (20 Hz – 2 kHz)
    │  Q: 0.7071 (Butterworth)
    │
  [HPF2 – only in 24 dB/oct mode]
    │
    ▼
LPF (StateVariableTPTFilter – lowpass)
    │  Cutoff: lpf_freq param (1 kHz – 20 kHz)
    │  Q: 0.7071 (Butterworth)
    │
  [LPF2 – only in 24 dB/oct mode]
    │
    ▼
Gain (SmoothedValue<float, Linear>)
    │  Target: 0.0 (muted) or 1.0 (open)
    │  Ramp: 10 ms → avoids clicks
    │
    ▼
Output samples
```

**Filter implementation:** `juce::dsp::StateVariableTPTFilter`  
Topology-Preserving Transform (TPT) design — no coefficient quantisation artefacts,  
stable at high cutoffs relative to sample rate, zero-delay feedback.

**Gain smoothing:** `juce::SmoothedValue<float, Linear>`  
10 ms linear ramp on any state change (transport start/stop, talkback press).

---

## 12. Host Compatibility Notes

### isRecording availability

Not all hosts expose `isRecording` via `AudioPlayHead`:

| Host | isPlaying | isRecording |
|------|-----------|-------------|
| Reaper | ✅ | ✅ |
| Pro Tools | ✅ | ✅ |
| Logic Pro | ✅ | ✅ (AU only) |
| Ableton Live | ✅ | ⚠️ Not always set |
| Studio One | ✅ | ✅ |
| Cubase | ✅ | ✅ |
| FL Studio | ✅ | ❌ |

**Fallback behaviour (code):**
```cpp
if (auto rec = pos->getIsRecording())
    isRecording = *rec;
else
    isRecording = isPlaying;  // conservative fallback
```

In hosts that don't report recording state, the plugin treats "playing" as
equivalent to "recording" — which is the safe choice for a mute gate.

### Standalone app

The Standalone target has no DAW host, so `getPlayHead()` returns `nullptr`.
The plugin defaults to "stopped" state → audio passes. This is correct behaviour
(Standalone is primarily for testing the UI and filter section).

---

## 13. Troubleshooting

### CMake can't find JUCE

**Symptom:** `FetchContent` step fails or hangs.

**Fixes:**
- Check internet connectivity (JUCE is downloaded on first configure)
- Use a local JUCE clone instead: clone JUCE to `./JUCE`, then replace the
  `FetchContent_Declare` block in `CMakeLists.txt` with:
  ```cmake
  add_subdirectory(JUCE)
  ```

### "Visual Studio 17 2022" generator not found

**Symptom:** CMake error "Could not find generator"

**Fix:** Ensure Visual Studio 2022 is installed, not just Build Tools.
Check: `cmake --help` lists `Visual Studio 17 2022` under Generators.

### AAX build fails: "AAXSDK not found"

**Symptom:** Linker errors mentioning AAX symbols.

**Fixes:**
1. Ensure you built the AAX SDK first (see §8 Step 2)
2. Verify the expected library path exists:
   - Windows: `<AAX_SDK>/Libs/Release/Win/AAXLibrary_x64.lib`
   - macOS: `<AAX_SDK>/Libs/Release/Mac/libAAXLibrary_libcpp.a`
3. The `cmake/AAXSupport.cmake` header lists all expected paths

### AU validation fails

**Symptom:** `auval` reports errors.

**Fixes:**
- Ensure `PLUGIN_MANUFACTURER_CODE` and `PLUGIN_CODE` in `CMakeLists.txt`
  are exactly 4 printable ASCII characters
- Manufacturer code must be registered with Apple (or use a private-use code
  during development)
- Run `auval -v aufx <PLUGIN_CODE> <MANUFACTURER_CODE>` and check the log

### Plugin not appearing in DAW after install

**Fixes:**
- Force a plugin rescan in your DAW
- Confirm the `.vst3` bundle is in the correct system folder, not just a user folder
- On macOS, check Gatekeeper hasn't quarantined the file:
  `xattr -d com.apple.quarantine AutoMute.vst3`

### Clicks / glitches on mute state changes

**Expected behaviour:** the 10 ms gain ramp in `SmoothedValue` should prevent this.

If you still hear clicks:
- Increase `DSP::GainRampSeconds` in `PluginDefines.h` (try 0.020 or 0.050)
- Some hosts call `processBlock` with very small buffer sizes — the ramp still
  works correctly but check host buffer size settings

---

## 14. Code Style

`.clang-format` is provided. Format all sources with:

```bash
# All .cpp and .h files under Source/
find Source -name "*.cpp" -o -name "*.h" | xargs clang-format -i
```

Or in Visual Studio: **Edit → Advanced → Format Document** (Ctrl+K, Ctrl+D)  
Or in VS Code with the clangd / clang-format extension installed.

**Key conventions:**
- 4-space indentation, no tabs
- JUCE-style `camelCase` for methods and variables
- `PascalCase` for types and classes
- `ALL_CAPS` only for C macros (avoid where possible)
- Every `AudioProcessor` override is `noexcept`-marked where the base allows it
- No raw `new`/`delete` — use JUCE's `std::unique_ptr` helpers

---

## 15. Licence

This project is provided as a starting point / reference implementation.  
Replace this section with your chosen licence (MIT, GPL, proprietary, etc.) before distribution.

JUCE is licensed separately — see [JUCE's licence page](https://juce.com/juce-7-licence/).  
AAX SDK is proprietary Avid technology — see your Avid developer agreement.
