//==============================================================================
// AutoMute – PluginEditor.cpp
//==============================================================================
#include "PluginEditor.h"

//==============================================================================
// Design tokens
//==============================================================================
namespace Colors
{
    const juce::Colour background   { 0xff1a1a1a };
    const juce::Colour headerBg     { 0xff222222 };
    const juce::Colour panelBorder  { 0xff3a3a3a };
    const juce::Colour panel        { 0xff272727 };

    const juce::Colour mutedRed     { 0xffcc3333 };
    const juce::Colour mutedRedDark { 0xff991f1f };
    const juce::Colour openGreen    { 0xff33cc66 };
    const juce::Colour openGreenDk  { 0xff1f9948 };

    const juce::Colour accent       { 0xff4488cc };
    const juce::Colour accentDark   { 0xff2a5a99 };

    const juce::Colour textPrimary  { 0xffe0e0e0 };
    const juce::Colour textSecond   { 0xff888888 };
    const juce::Colour textDim      { 0xff555555 };
}

//==============================================================================
// AutoMuteLookAndFeel – custom rotary slider + ComboBox styling
//==============================================================================
class AutoMuteLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AutoMuteLookAndFeel()
    {
        // Slider colours
        setColour (juce::Slider::rotarySliderFillColourId,    Colors::accent);
        setColour (juce::Slider::rotarySliderOutlineColourId,  Colors::panelBorder);
        setColour (juce::Slider::thumbColourId,               Colors::accent.brighter (0.2f));
        setColour (juce::Slider::trackColourId,               Colors::panel);

        // ComboBox colours
        setColour (juce::ComboBox::backgroundColourId,   Colors::panel);
        setColour (juce::ComboBox::outlineColourId,       Colors::panelBorder);
        setColour (juce::ComboBox::textColourId,          Colors::textPrimary);
        setColour (juce::ComboBox::arrowColourId,         Colors::textSecond);
        setColour (juce::ComboBox::buttonColourId,        Colors::accentDark);

        // PopupMenu colours
        setColour (juce::PopupMenu::backgroundColourId,          Colors::panel);
        setColour (juce::PopupMenu::textColourId,                Colors::textPrimary);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Colors::accentDark);
        setColour (juce::PopupMenu::highlightedTextColourId,       juce::Colours::white);

        // Label colours
        setColour (juce::Label::textColourId, Colors::textPrimary);
    }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPos,
                           float startAngle, float endAngle,
                           juce::Slider& /*slider*/) override
    {
        const float cx     = static_cast<float> (x) + static_cast<float> (width)  * 0.5f;
        const float cy     = static_cast<float> (y) + static_cast<float> (height) * 0.5f;
        const float radius = static_cast<float> (juce::jmin (width, height)) * 0.5f - 4.0f;
        const float angle  = startAngle + sliderPos * (endAngle - startAngle);

        // ── Track ring ──────────────────────────────────────────────────────
        g.setColour (Colors::panelBorder);
        g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 2.0f);

        // ── Filled arc (start → current position) ───────────────────────────
        {
            juce::Path arc;
            arc.addArc (cx - radius, cy - radius,
                        radius * 2.0f, radius * 2.0f,
                        startAngle, angle, true);
            g.setColour (Colors::accent);
            g.strokePath (arc, juce::PathStrokeType (3.0f,
                                                     juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }

        // ── Knob body ────────────────────────────────────────────────────────
        const float kr = radius * 0.58f;
        juce::ColourGradient bodyGrad (
            Colors::panel.brighter (0.12f), cx - kr, cy - kr,
            Colors::panel.darker   (0.20f), cx + kr, cy + kr, false);
        g.setGradientFill (bodyGrad);
        g.fillEllipse (cx - kr, cy - kr, kr * 2.0f, kr * 2.0f);

        // Knob rim
        g.setColour (Colors::panelBorder.brighter (0.1f));
        g.drawEllipse (cx - kr, cy - kr, kr * 2.0f, kr * 2.0f, 1.0f);

        // ── Pointer ──────────────────────────────────────────────────────────
        {
            const float pointerLen = kr * 0.7f;
            const float thickness  = 2.5f;

            juce::Path ptr;
            ptr.addRectangle (-thickness * 0.5f, -(kr * 0.95f), thickness, pointerLen);
            ptr.applyTransform (juce::AffineTransform::rotation (angle)
                                    .translated (cx, cy));

            g.setColour (Colors::accent.brighter (0.4f));
            g.fillPath (ptr);
        }
    }
};

//==============================================================================
// StateButton
//==============================================================================
void StateButton::setMuted (bool muted)
{
    if (isMuted == muted) return;
    isMuted = muted;
    repaint();
}

void StateButton::paint (juce::Graphics& g)
{
    const auto  bounds  = getLocalBounds().toFloat().reduced (6.0f);
    const float cx      = bounds.getCentreX();
    const float cy      = bounds.getCentreY();
    const float radius  = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;

    // Colour pair based on mute state
    const juce::Colour baseColour = isMuted ? Colors::mutedRed   : Colors::openGreen;
    const juce::Colour darkColour = isMuted ? Colors::mutedRedDark : Colors::openGreenDk;

    const juce::Colour fill = isDown ? baseColour.brighter (0.20f)
                                     : (hovered ? baseColour.brighter (0.07f) : baseColour);

    // ── Outer glow ring when hovered / pressed ───────────────────────────────
    if (hovered || isDown)
    {
        const float glowR = radius + (isDown ? 5.0f : 8.0f);
        juce::ColourGradient glow (fill.withAlpha (isDown ? 0.25f : 0.12f), cx, cy,
                                   fill.withAlpha (0.0f), cx + glowR, cy, true);
        g.setGradientFill (glow);
        g.fillEllipse (cx - glowR, cy - glowR, glowR * 2.0f, glowR * 2.0f);
    }

    // ── Drop shadow ──────────────────────────────────────────────────────────
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (cx - radius + 2.0f, cy - radius + 4.0f, radius * 2.0f, radius * 2.0f);

    // ── Main circle – radial gradient from top-centre ────────────────────────
    juce::ColourGradient mainGrad (
        fill.brighter (0.30f), cx, cy - radius * 0.55f,
        darkColour,            cx, cy + radius * 0.70f, false);
    g.setGradientFill (mainGrad);
    g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

    // ── Rim ─────────────────────────────────────────────────────────────────
    g.setColour (fill.brighter (0.25f));
    g.drawEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.5f);

    // ── Specular highlight arc (top-left) ────────────────────────────────────
    {
        juce::Path hi;
        const float hiR = radius * 0.72f;
        hi.addArc (cx - hiR, cy - hiR * 1.05f,
                   hiR * 2.0f, hiR * 2.0f,
                   juce::MathConstants<float>::pi * 1.10f,
                   juce::MathConstants<float>::pi * 1.62f, true);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.strokePath (hi, juce::PathStrokeType (2.0f));
    }

    // ── State label ──────────────────────────────────────────────────────────
    g.setColour (juce::Colours::white.withAlpha (0.92f));

    const float labelFontSz = radius * 0.34f;

    // Icon glyph above text
    const juce::String icon  = isMuted ? juce::CharPointer_UTF8 ("\xe2\x8f\xb9") // ⏹
                                       : juce::CharPointer_UTF8 ("\xe2\x96\xb6"); // ▶
    g.setFont (juce::Font (juce::FontOptions{}.withHeight (labelFontSz * 1.4f)));
    g.drawText (icon,
                juce::Rectangle<float> (cx - radius, cy - radius * 0.45f,
                                        radius * 2.0f, radius * 0.55f),
                juce::Justification::centred, false);

    // State text
    g.setFont (juce::Font (juce::FontOptions{}.withHeight (labelFontSz).withStyle ("Bold")));
    g.drawText (isMuted ? "MUTED" : "OPEN",
                juce::Rectangle<float> (cx - radius, cy + radius * 0.05f,
                                        radius * 2.0f, radius * 0.50f),
                juce::Justification::centred, false);

    // Pressed indicator
    if (isDown)
    {
        g.setFont (juce::Font (juce::FontOptions{}.withHeight (labelFontSz * 0.65f)));
        g.setColour (juce::Colours::white.withAlpha (0.60f));
        g.drawText ("OVERRIDE",
                    juce::Rectangle<float> (cx - radius, cy + radius * 0.50f,
                                            radius * 2.0f, radius * 0.40f),
                    juce::Justification::centred, false);
    }
}

void StateButton::mouseDown (const juce::MouseEvent&)
{
    isDown = true;
    repaint();
    if (onTalkback) onTalkback (true);
}

void StateButton::mouseUp (const juce::MouseEvent&)
{
    isDown = false;
    repaint();
    if (onTalkback) onTalkback (false);
}

void StateButton::mouseEnter (const juce::MouseEvent&) { hovered = true;  repaint(); }
void StateButton::mouseExit  (const juce::MouseEvent&) { hovered = false; repaint(); }

//==============================================================================
// ModeButton
//==============================================================================
ModeButton::ModeButton (const juce::String& top, const juce::String& bottom)
    : topText (top), bottomText (bottom)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ModeButton::setSelected (bool sel)
{
    if (selected == sel) return;
    selected = sel;
    repaint();
}

void ModeButton::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f);

    // Background
    const juce::Colour bg = selected  ? Colors::accent
                           : hovered  ? Colors::panel.brighter (0.06f)
                                      : Colors::panel;

    g.setColour (bg);
    g.fillRoundedRectangle (bounds, 5.0f);

    // Border
    g.setColour (selected ? Colors::accent.brighter (0.25f) : Colors::panelBorder);
    g.drawRoundedRectangle (bounds, 5.0f, selected ? 1.5f : 1.0f);

    // Top label (larger)
    g.setFont (juce::Font (juce::FontOptions{}.withHeight (13.0f).withStyle ("Bold")));
    g.setColour (selected ? juce::Colours::white : Colors::textSecond);
    g.drawText (topText,
                bounds.withHeight (bounds.getHeight() * 0.58f),
                juce::Justification::centredBottom, false);

    // Bottom label (smaller)
    g.setFont (juce::Font (juce::FontOptions{}.withHeight (9.0f)));
    g.setColour (selected ? juce::Colours::white.withAlpha (0.7f) : Colors::textDim);
    g.drawText (bottomText,
                bounds.removeFromBottom (bounds.getHeight() * 0.42f),
                juce::Justification::centredTop, false);
}

void ModeButton::mouseDown  (const juce::MouseEvent&) { if (onClick) onClick(); }
void ModeButton::mouseEnter (const juce::MouseEvent&) { hovered = true;  repaint(); }
void ModeButton::mouseExit  (const juce::MouseEvent&) { hovered = false; repaint(); }

//==============================================================================
// AutoMuteAudioProcessorEditor
//==============================================================================
AutoMuteAudioProcessorEditor::AutoMuteAudioProcessorEditor (AutoMuteAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    // ── Look and Feel ────────────────────────────────────────────────────────
    laf = std::make_unique<AutoMuteLookAndFeel>();
    setLookAndFeel (laf.get());

    // Plugin window size (fixed)
    setSize (UI::PluginWidth, UI::PluginHeight);
    setResizable (false, false);

    // ── Header ───────────────────────────────────────────────────────────────
    titleLabel.setText ("AUTOMUTE", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (juce::FontOptions{}.withHeight (15.0f).withStyle ("Bold")));
    titleLabel.setColour (juce::Label::textColourId, Colors::textPrimary);
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);

    versionLabel.setText ("v" AUTOMUTE_VERSION_STRING, juce::dontSendNotification);
    versionLabel.setFont (juce::Font (juce::FontOptions{}.withHeight (10.0f)));
    versionLabel.setColour (juce::Label::textColourId, Colors::textSecond);
    versionLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (versionLabel);

    // ── State button ─────────────────────────────────────────────────────────
    stateButton.onTalkback = [this] (bool active)
    {
        audioProcessor.setTalkback (active);
    };
    stateButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (stateButton);

    talkbackHintLabel.setText ("hold to override", juce::dontSendNotification);
    talkbackHintLabel.setFont (juce::Font (juce::FontOptions{}.withHeight (10.0f)));
    talkbackHintLabel.setColour (juce::Label::textColourId, Colors::textSecond);
    talkbackHintLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (talkbackHintLabel);

    // ── Mode section ──────────────────────────────────────────────────────────
    modeSectionLabel.setText ("MODE", juce::dontSendNotification);
    modeSectionLabel.setFont (juce::Font (juce::FontOptions{}.withHeight (9.5f).withStyle ("Bold")));
    modeSectionLabel.setColour (juce::Label::textColourId, Colors::textSecond);
    modeSectionLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (modeSectionLabel);

    modePlayButton.onClick = [this] { setTransportMode (0); };
    modeRecButton .onClick = [this] { setTransportMode (1); };
    modeInvButton .onClick = [this] { setTransportMode (2); };

    addAndMakeVisible (modePlayButton);
    addAndMakeVisible (modeRecButton);
    addAndMakeVisible (modeInvButton);

    // ── HPF knob ─────────────────────────────────────────────────────────────
    hpfKnob.setSliderStyle (juce::Slider::Rotary);
    hpfKnob.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    hpfKnob.setPopupDisplayEnabled (true, false, this);
    hpfKnob.setTooltip ("High-pass filter frequency (20 Hz – 2 kHz)");
    addAndMakeVisible (hpfKnob);

    hpfTitleLabel.setText ("HPF", juce::dontSendNotification);
    hpfTitleLabel.setFont (juce::Font (juce::FontOptions{}.withHeight (10.0f).withStyle ("Bold")));
    hpfTitleLabel.setColour (juce::Label::textColourId, Colors::textSecond);
    hpfTitleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (hpfTitleLabel);

    hpfValueLabel.setFont (juce::Font (juce::FontOptions{}.withHeight (9.5f)));
    hpfValueLabel.setColour (juce::Label::textColourId, Colors::accent.brighter (0.1f));
    hpfValueLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (hpfValueLabel);

    hpfAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.apvts, ParamID::HpfFreq, hpfKnob);

    // ── LPF knob ─────────────────────────────────────────────────────────────
    lpfKnob.setSliderStyle (juce::Slider::Rotary);
    lpfKnob.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    lpfKnob.setPopupDisplayEnabled (true, false, this);
    lpfKnob.setTooltip ("Low-pass filter frequency (1 kHz – 20 kHz)");
    addAndMakeVisible (lpfKnob);

    lpfTitleLabel.setText ("LPF", juce::dontSendNotification);
    lpfTitleLabel.setFont (juce::Font (juce::FontOptions{}.withHeight (10.0f).withStyle ("Bold")));
    lpfTitleLabel.setColour (juce::Label::textColourId, Colors::textSecond);
    lpfTitleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (lpfTitleLabel);

    lpfValueLabel.setFont (juce::Font (juce::FontOptions{}.withHeight (9.5f)));
    lpfValueLabel.setColour (juce::Label::textColourId, Colors::accent.brighter (0.1f));
    lpfValueLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (lpfValueLabel);

    lpfAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.apvts, ParamID::LpfFreq, lpfKnob);

    // ── Slope combo ───────────────────────────────────────────────────────────
    slopeBox.addItem ("12 dB/oct", 1);
    slopeBox.addItem ("24 dB/oct", 2);
    slopeBox.setTooltip ("Filter rolloff slope per octave");
    addAndMakeVisible (slopeBox);

    slopeTitleLabel.setText ("SLOPE", juce::dontSendNotification);
    slopeTitleLabel.setFont (juce::Font (juce::FontOptions{}.withHeight (10.0f).withStyle ("Bold")));
    slopeTitleLabel.setColour (juce::Label::textColourId, Colors::textSecond);
    slopeTitleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (slopeTitleLabel);

    slopeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        audioProcessor.apvts, ParamID::FilterSlope, slopeBox);

    // ── Initial sync ──────────────────────────────────────────────────────────
    syncModeButtons();
    syncFilterValueLabels();
    stateButton.setMuted (audioProcessor.isCurrentlyMuted());
    lastMutedState = audioProcessor.isCurrentlyMuted();

    startTimerHz (UI::StatePollingHz);
}

AutoMuteAudioProcessorEditor::~AutoMuteAudioProcessorEditor()
{
    stopTimer();

    // Destroy attachments before the sliders go out of scope
    hpfAttachment.reset();
    lpfAttachment.reset();
    slopeAttachment.reset();

    setLookAndFeel (nullptr);
}

//==============================================================================
// Timer callback (30 Hz)
//==============================================================================
void AutoMuteAudioProcessorEditor::timerCallback()
{
    // Sync mute state
    const bool muted = audioProcessor.isCurrentlyMuted();
    if (muted != lastMutedState)
    {
        lastMutedState = muted;
        stateButton.setMuted (muted);
        repaint();
    }

    // Sync mode buttons (handles undo / automation / MIDI-mapped changes)
    syncModeButtons();

    // Sync filter value labels
    syncFilterValueLabels();
}

//==============================================================================
// Mode management
//==============================================================================
void AutoMuteAudioProcessorEditor::setTransportMode (int modeIndex)
{
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (
            audioProcessor.apvts.getParameter (ParamID::Mode)))
    {
        *param = modeIndex;
    }
    syncModeButtons();
}

void AutoMuteAudioProcessorEditor::syncModeButtons()
{
    int current = 0;
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (
            audioProcessor.apvts.getParameter (ParamID::Mode)))
    {
        current = param->getIndex();
    }

    modePlayButton.setSelected (current == 0);
    modeRecButton .setSelected (current == 1);
    modeInvButton .setSelected (current == 2);
}

//==============================================================================
// Filter value labels
//==============================================================================
void AutoMuteAudioProcessorEditor::syncFilterValueLabels()
{
    auto formatHz = [] (float v) -> juce::String
    {
        if (v >= 1000.0f)  return juce::String (v / 1000.0f, 1) + " kHz";
        return juce::String (static_cast<int> (v + 0.5f)) + " Hz";
    };

    if (auto* p = audioProcessor.apvts.getRawParameterValue (ParamID::HpfFreq))
        hpfValueLabel.setText (formatHz (*p), juce::dontSendNotification);

    if (auto* p = audioProcessor.apvts.getRawParameterValue (ParamID::LpfFreq))
        lpfValueLabel.setText (formatHz (*p), juce::dontSendNotification);
}

//==============================================================================
// Paint
//==============================================================================
void AutoMuteAudioProcessorEditor::paint (juce::Graphics& g)
{
    const float w = static_cast<float> (getWidth());
    const float h = static_cast<float> (getHeight());

    // ── Background gradient ───────────────────────────────────────────────────
    juce::ColourGradient bg (
        Colors::background.brighter (0.04f), 0, 0,
        Colors::background.darker   (0.04f), 0, h, false);
    g.setGradientFill (bg);
    g.fillAll();

    // ── Header bar ───────────────────────────────────────────────────────────
    g.setColour (Colors::headerBg);
    g.fillRect (0, 0, static_cast<int> (w), 36);

    g.setColour (Colors::panelBorder);
    g.drawLine (0.0f, 36.0f, w, 36.0f, 1.0f);

    // ── State area background panel ───────────────────────────────────────────
    // Subtle rounded rect behind the big button
    {
        const float panelMargin = 16.0f;
        const auto panelBounds = juce::Rectangle<float> (
            panelMargin, 42.0f,
            w - panelMargin * 2.0f, 148.0f);

        g.setColour (Colors::panel);
        g.fillRoundedRectangle (panelBounds, 8.0f);
        g.setColour (Colors::panelBorder);
        g.drawRoundedRectangle (panelBounds, 8.0f, 1.0f);
    }

    // ── Separator above mode row ──────────────────────────────────────────────
    g.setColour (Colors::panelBorder);
    g.drawLine (12.0f, 195.0f, w - 12.0f, 195.0f, 1.0f);

    // ── Separator above filter row ────────────────────────────────────────────
    g.drawLine (12.0f, 244.0f, w - 12.0f, 244.0f, 1.0f);

    // ── Section label: FILTERS ────────────────────────────────────────────────
    g.setFont (juce::Font (juce::FontOptions{}.withHeight (9.5f).withStyle ("Bold")));
    g.setColour (Colors::textSecond);
    g.drawText ("FILTERS", 14, 248, 60, 12, juce::Justification::centredLeft, false);

    // ── State / mute colour band on left edge ─────────────────────────────────
    const juce::Colour edgeCol = lastMutedState ? Colors::mutedRed : Colors::openGreen;
    juce::ColourGradient edgeGrad (
        edgeCol.withAlpha (0.7f), 0.0f, 60.0f,
        edgeCol.withAlpha (0.0f), 8.0f, 60.0f, false);
    g.setGradientFill (edgeGrad);
    g.fillRect (0, 42, 8, 146);
}

//==============================================================================
// Layout
//==============================================================================
void AutoMuteAudioProcessorEditor::resized()
{
    const int W = getWidth();

    // ── Header ────────────────────────────────────────────────────────────────
    titleLabel  .setBounds (10,  9, 200, UI::HeaderHeight - 18);
    versionLabel.setBounds (200, 9, W - 210, UI::HeaderHeight - 18);

    // ── State button ──────────────────────────────────────────────────────────
    const int btnSize = UI::StateBtnSize;
    const int btnX    = (W - btnSize) / 2;
    stateButton      .setBounds (btnX,       54,  btnSize, btnSize);
    talkbackHintLabel.setBounds (btnX - 40, 177, btnSize + 80, 14);

    // ── Mode row ──────────────────────────────────────────────────────────────
    modeSectionLabel.setBounds (12, 200, 40, 12);

    constexpr int modeBtnW = UI::ModeBtnWidth;
    constexpr int modeBtnH = UI::ModeBtnHeight;
    constexpr int modeGap  =   6;
    constexpr int modeY    = 198;

    const int modeGroupW = modeBtnW * 3 + modeGap * 2;
    const int modeStartX = (W - modeGroupW) / 2;

    modePlayButton.setBounds (modeStartX,                          modeY, modeBtnW, modeBtnH);
    modeRecButton .setBounds (modeStartX + modeBtnW + modeGap,     modeY, modeBtnW, modeBtnH);
    modeInvButton .setBounds (modeStartX + (modeBtnW + modeGap)*2, modeY, modeBtnW, modeBtnH);

    // ── Filter row ────────────────────────────────────────────────────────────
    constexpr int filterY      = 262;
    constexpr int knobSize     = UI::KnobSize;
    constexpr int filterLabelH =  13;
    constexpr int filterValueH =  13;
    constexpr int filterColW   =  80;

    // HPF column (left)
    const int hpfColX = 30;
    hpfTitleLabel.setBounds (hpfColX, filterY, filterColW, filterLabelH);
    hpfKnob      .setBounds (hpfColX + (filterColW - knobSize) / 2,
                             filterY + filterLabelH + 2, knobSize, knobSize);
    hpfValueLabel.setBounds (hpfColX, filterY + filterLabelH + knobSize + 4,
                             filterColW, filterValueH);

    // LPF column (right)
    const int lpfColX = W - 30 - filterColW;
    lpfTitleLabel.setBounds (lpfColX, filterY, filterColW, filterLabelH);
    lpfKnob      .setBounds (lpfColX + (filterColW - knobSize) / 2,
                             filterY + filterLabelH + 2, knobSize, knobSize);
    lpfValueLabel.setBounds (lpfColX, filterY + filterLabelH + knobSize + 4,
                             filterColW, filterValueH);

    // Slope column (centre)
    constexpr int slopeW = 100;
    const int     slopeX = (W - slopeW) / 2;
    slopeTitleLabel.setBounds (slopeX, filterY,      slopeW, filterLabelH);
    slopeBox       .setBounds (slopeX, filterY + 22, slopeW, 24);
}
