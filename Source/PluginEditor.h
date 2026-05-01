//==============================================================================
// AutoMute – PluginEditor.h
//
// UI Components:
//   StateButton  – large centre button; displays mute state, acts as talkback
//   ModeButton   – compact mode-selector tile (3 of them in a row)
//   AutoMuteAudioProcessorEditor – main editor, 420 × 350 px
//==============================================================================
#pragma once

#include <JuceHeader.h>
#include "PluginDefines.h"
#include "PluginProcessor.h"

//==============================================================================
/**
 * Central state indicator + momentary talkback button.
 *
 * • Mouse-down  → activates talkback (inverts current gate state)
 * • Mouse-up    → deactivates talkback
 * • Colour/text reflects the *current* mute state as reported by the processor
 */
class StateButton : public juce::Component
{
public:
    /** Called with (true) on press, (false) on release. */
    std::function<void (bool)> onTalkback;

    /**
     * Update the displayed mute state.  Called from the UI timer thread.
     * No-op if state hasn't changed (avoids unnecessary repaints).
     */
    void setMuted (bool muted);

    bool getMuted() const noexcept { return isMuted; }

    void paint      (juce::Graphics&) override;
    void mouseDown  (const juce::MouseEvent&) override;
    void mouseUp    (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;

private:
    bool isMuted  = false;
    bool isDown   = false;
    bool hovered  = false;
};

//==============================================================================
/**
 * One of three transport-mode selector buttons.
 *
 * Draws itself differently when selected vs. hovered vs. idle.
 * Calls onClick when the user clicks on it.
 */
class ModeButton : public juce::Component
{
public:
    ModeButton (const juce::String& topText, const juce::String& bottomText);

    std::function<void()> onClick;

    /** Mark this button as the currently active mode. */
    void setSelected (bool sel);
    bool isSelected() const noexcept { return selected; }

    void paint      (juce::Graphics&) override;
    void mouseDown  (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit  (const juce::MouseEvent&) override;

private:
    juce::String topText, bottomText;
    bool selected = false;
    bool hovered  = false;
};

//==============================================================================
/**
 * Main plugin editor.
 *
 * Layout (420 × 350 px):
 *
 *  ┌─────────────────────────────────────────────────┐
 *  │ AUTOMUTE                                  v1.0  │  ← header (36 px)
 *  ├─────────────────────────────────────────────────┤
 *  │                                                 │
 *  │               ╔══════════════╗                  │
 *  │               ║  MUTED/OPEN  ║                  │  ← 120 px button
 *  │               ╚══════════════╝                  │
 *  │              hold to override                   │
 *  │                                                 │
 *  ├─────────────────────────────────────────────────┤
 *  │   MODE  [ PLAY MODE ]  [ REC MODE ]  [ INV ]   │  ← mode row
 *  ├─────────────────────────────────────────────────┤
 *  │ FILTERS ─────────────────────────────────────── │
 *  │  [HPF]        [SLOPE combo]        [LPF]        │  ← filter row
 *  └─────────────────────────────────────────────────┘
 */
class AutoMuteAudioProcessorEditor : public juce::AudioProcessorEditor,
                                        private juce::Timer
{
public:
    explicit AutoMuteAudioProcessorEditor (AutoMuteAudioProcessor& p);
    ~AutoMuteAudioProcessorEditor() override;

    void paint   (juce::Graphics&) override;
    void resized () override;

private:
    //==========================================================================
    // Timer (30 Hz) – polls processor state and refreshes UI
    //==========================================================================
    void timerCallback() override;

    //==========================================================================
    // Helpers
    //==========================================================================
    void setTransportMode (int modeIndex);
    void syncModeButtons();
    void syncFilterValueLabels();

    //==========================================================================
    AutoMuteAudioProcessor& audioProcessor;

    // Custom look-and-feel (owned, outlives all child components)
    std::unique_ptr<juce::LookAndFeel> laf;

    //==========================================================================
    // Header
    juce::Label titleLabel;
    juce::Label versionLabel;

    //==========================================================================
    // State display + talkback
    StateButton stateButton;
    juce::Label talkbackHintLabel;

    //==========================================================================
    // Mode selector
    juce::Label  modeSectionLabel;
    ModeButton   modePlayButton { "PLAY", "play mode" };
    ModeButton   modeRecButton  { "REC",  "rec mode"  };
    ModeButton   modeInvButton  { "INV",  "inv mode"  };

    //==========================================================================
    // Filter controls
    juce::Slider   hpfKnob, lpfKnob;
    juce::ComboBox slopeBox;

    juce::Label hpfTitleLabel, lpfTitleLabel, slopeTitleLabel;
    juce::Label hpfValueLabel, lpfValueLabel;

    // APVTS attachments (keep alive for the lifetime of the sliders/combo)
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   hpfAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   lpfAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> slopeAttachment;

    //==========================================================================
    bool lastMutedState = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AutoMuteAudioProcessorEditor)
};
