//==============================================================================
// AutoMute – PluginDefines.h
//
// Central header for compile-time constants, parameter ID strings, and
// version metadata.  Include this in any translation unit that needs them;
// it has no dependencies and is safe to include everywhere.
//==============================================================================
#pragma once

//==============================================================================
// Version
//==============================================================================
#define AUTOMUTE_VERSION_MAJOR  1
#define AUTOMUTE_VERSION_MINOR  0
#define AUTOMUTE_VERSION_PATCH  0

// Packed integer: 0x00MMNNPP   M=major  N=minor  P=patch
#define AUTOMUTE_VERSION_INT    0x00010000

#define AUTOMUTE_VERSION_STRING "1.0.0"

//==============================================================================
// Company / Plugin identity strings
// These must match the values in CMakeLists.txt  (PLUGIN_MANUFACTURER_CODE /
// PLUGIN_CODE).  Changing them will break preset compatibility.
//==============================================================================
#define AUTOMUTE_COMPANY_NAME   "1032Studios"
#define AUTOMUTE_PLUGIN_NAME    "AutoMute"
#define AUTOMUTE_PLUGIN_DESC    "Transport-aware mute gate with HPF/LPF filters"

//==============================================================================
// Parameter IDs
// Use these string constants everywhere instead of bare string literals so
// that a rename only needs to happen in one place.
//==============================================================================
namespace ParamID
{
    static constexpr const char* Mode        = "mode";
    static constexpr const char* HpfFreq     = "hpf_freq";
    static constexpr const char* LpfFreq     = "lpf_freq";
    static constexpr const char* FilterSlope = "filter_slope";
}

//==============================================================================
// Parameter version tags
// Bump when a parameter's semantics change in a way that breaks old presets.
//==============================================================================
namespace ParamVersion
{
    static constexpr int Mode        = 1;
    static constexpr int HpfFreq     = 1;
    static constexpr int LpfFreq     = 1;
    static constexpr int FilterSlope = 1;
}

//==============================================================================
// Audio DSP constants
//==============================================================================
namespace DSP
{
    /** Gain ramp time in seconds – avoids audible clicks on state transitions */
    static constexpr double GainRampSeconds = 0.010;   // 10 ms

    /** HPF range Hz */
    static constexpr float HpfMinHz  =    20.0f;
    static constexpr float HpfMaxHz  =  2000.0f;
    static constexpr float HpfDefHz  =    80.0f;

    /** LPF range Hz */
    static constexpr float LpfMinHz  =  1000.0f;
    static constexpr float LpfMaxHz  = 20000.0f;
    static constexpr float LpfDefHz  = 18000.0f;

    /**
     * Butterworth Q for each 2nd-order biquad stage.
     * 1 / sqrt(2) ≈ 0.7071 gives maximally-flat passband response
     * for a single (12 dB/oct) stage.  We use the same value for the
     * cascaded (24 dB/oct) pair; the result is slightly gentler than
     * true 4th-order Butterworth but sounds excellent on talkback mics.
     */
    static constexpr float ButterQ = 0.7071f;
}

//==============================================================================
// UI constants
//==============================================================================
namespace UI
{
    static constexpr int PluginWidth     = 420;
    static constexpr int PluginHeight    = 350;
    static constexpr int HeaderHeight    =  36;
    static constexpr int StateBtnSize    = 120;
    static constexpr int ModeBtnWidth    = 102;
    static constexpr int ModeBtnHeight   =  36;
    static constexpr int KnobSize        =  52;

    /** Timer rate used to poll transport / mute state from the UI thread */
    static constexpr int StatePollingHz  = 30;
}

//==============================================================================
// Build-time assertions (checked once at compile time, zero runtime cost)
//==============================================================================
static_assert (DSP::HpfMinHz < DSP::HpfMaxHz,   "HPF min must be < max");
static_assert (DSP::LpfMinHz < DSP::LpfMaxHz,   "LPF min must be < max");
static_assert (DSP::HpfDefHz >= DSP::HpfMinHz &&
               DSP::HpfDefHz <= DSP::HpfMaxHz,  "HPF default out of range");
static_assert (DSP::LpfDefHz >= DSP::LpfMinHz &&
               DSP::LpfDefHz <= DSP::LpfMaxHz,  "LPF default out of range");
static_assert (UI::PluginWidth  > 0, "Plugin width must be positive");
static_assert (UI::PluginHeight > 0, "Plugin height must be positive");
