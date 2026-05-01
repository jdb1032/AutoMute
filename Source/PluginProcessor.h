//==============================================================================
// AutoMute – PluginProcessor.h
//
// Transport-aware mute gate with:
//   • 3 selectable transport modes (Playback / Record / Inverse)
//   • Momentary talkback override
//   • High-pass + low-pass filters (12 or 24 dB/oct)
//   • 10 ms smoothed gain ramp to prevent clicks
//==============================================================================
#pragma once

#include <JuceHeader.h>
#include "PluginDefines.h"

//==============================================================================
/**
 * Controls when the channel is muted vs. open relative to DAW transport state.
 *
 *  Playback  (default) – Stop=Open | Play=Muted  | Record=Muted
 *  Record              – Stop=Open | Play=Open   | Record=Muted
 *  Inverse             – Stop=Muted| Play=Open   | Record=Open
 */
enum class TransportMode : int
{
    Playback = 0,
    Record   = 1,
    Inverse  = 2
};

//==============================================================================
class AutoMuteAudioProcessor : public juce::AudioProcessor
{
public:
    //==========================================================================
    AutoMuteAudioProcessor();
    ~AutoMuteAudioProcessor() override;

    //==========================================================================
    // AudioProcessor overrides
    //==========================================================================
    void prepareToPlay   (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==========================================================================
    // Editor
    //==========================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==========================================================================
    // Plugin identity
    //==========================================================================
    const juce::String getName() const override  { return JucePlugin_Name; }
    bool   acceptsMidi()  const override          { return false; }
    bool   producesMidi() const override          { return false; }
    bool   isMidiEffect() const override          { return false; }
    double getTailLengthSeconds() const override  { return 0.0; }

    //==========================================================================
    // Programs (not used – required by base class)
    //==========================================================================
    int  getNumPrograms() override               { return 1; }
    int  getCurrentProgram() override            { return 0; }
    void setCurrentProgram (int) override        {}
    const juce::String getProgramName (int) override  { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==========================================================================
    // State persistence
    //==========================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    // Thread-safe UI ↔ audio communication
    //==========================================================================

    /**
     * Called from the UI thread to activate/deactivate the momentary talkback.
     * Sets an atomic flag read on the audio thread – lock-free.
     */
    void setTalkback (bool active) noexcept { talkbackActive.store (active, std::memory_order_relaxed); }
    bool getTalkback() const noexcept       { return talkbackActive.load (std::memory_order_relaxed); }

    /**
     * Written on the audio thread, polled by the UI timer at ~30 Hz.
     * Returns the last computed mute state (after talkback inversion).
     */
    bool isCurrentlyMuted() const noexcept  { return currentlyMuted.load (std::memory_order_relaxed); }

    //==========================================================================
    // Parameter tree (public so the editor can attach sliders/combos)
    //==========================================================================
    juce::AudioProcessorValueTreeState apvts;

    /** Builds the parameter layout.  Called once from the constructor. */
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    //==========================================================================
    // Internal helpers
    //==========================================================================

    /**
     * Pure function: given transport flags and the active mode, returns true
     * if the signal should be muted.  Inline + noexcept → zero overhead.
     */
    static bool calculateMutedState (bool isPlaying,
                                     bool isRecording,
                                     TransportMode mode) noexcept;

    /**
     * Re-programs filter coefficients when HPF/LPF frequency or slope changes.
     * Guards against redundant updates with cached last-values.
     * Safe to call from processBlock (no allocation, no locks).
     */
    void updateFilters() noexcept;

    //==========================================================================
    // Cached typed parameter pointers
    // Retrieved once in the constructor via dynamic_cast; thereafter read-only.
    // Reading an atomic<float>* on the audio thread is safe per JUCE guidelines.
    //==========================================================================
    juce::AudioParameterChoice* modeParam        = nullptr;
    juce::AudioParameterFloat*  hpfFreqParam     = nullptr;
    juce::AudioParameterFloat*  lpfFreqParam     = nullptr;
    juce::AudioParameterChoice* filterSlopeParam = nullptr;

    //==========================================================================
    // Shared state (atomic – no locks needed)
    //==========================================================================
    std::atomic<bool> talkbackActive { false };   ///< set by UI thread
    std::atomic<bool> currentlyMuted { false };   ///< written by audio thread

    //==========================================================================
    // Gain smoothing
    // Linear ramp over 10 ms prevents audible clicks on state transitions.
    //==========================================================================
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gainSmoother;

    //==========================================================================
    // Filter bank
    //
    // Each TPT State-Variable Filter is 12 dB/oct (2nd order).
    // Cascading two stages gives 24 dB/oct.
    //
    // Layout per channel:
    //   hpf1 → [hpf2] → lpf1 → [lpf2]
    //   brackets = only active in 24 dB/oct mode
    //==========================================================================
    juce::dsp::StateVariableTPTFilter<float> hpf1, hpf2;
    juce::dsp::StateVariableTPTFilter<float> lpf1, lpf2;

    // Cache last-programmed values to skip redundant coefficient updates
    double currentSampleRate = 44100.0;
    float  lastHpfFreq       = -1.0f;
    float  lastLpfFreq       = -1.0f;
    int    lastFilterSlope   = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoMuteAudioProcessor)
};
