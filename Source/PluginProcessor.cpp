//==============================================================================
// AutoMute – PluginProcessor.cpp
//==============================================================================
#include "PluginProcessor.h"

#include "PluginEditor.h"

//==============================================================================
// Parameter layout
//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout AutoMuteAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // ── Transport mode ───────────────────────────────────────────────────────
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ParamID::Mode, ParamVersion::Mode}, "Transport Mode",
        juce::StringArray{"Playback", "Record", "Inverse"},
        0)); // default: Playback mode

    // ── HPF frequency  20 Hz – 2 kHz ────────────────────────────────────────
    // Skew factor 0.3 concentrates resolution at the low end (more useful for HPF)
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ParamID::HpfFreq, ParamVersion::HpfFreq}, "HPF Frequency",
        juce::NormalisableRange<float>(DSP::HpfMinHz, DSP::HpfMaxHz, 0.1f, 0.30f), DSP::HpfDefHz,
        juce::AudioParameterFloatAttributes{}
            .withLabel("Hz")
            .withStringFromValueFunction([](float v, int) {
                return v < 1000.0f ? juce::String(static_cast<int>(v + 0.5f)) + " Hz"
                                   : juce::String(v / 1000.0f, 2) + " kHz";
            })
            .withValueFromStringFunction([](const juce::String& s) {
                const float val = s.getFloatValue();
                return s.containsIgnoreCase("k") ? val * 1000.0f : val;
            })));

    // ── LPF frequency  1 kHz – 20 kHz ───────────────────────────────────────
    // Skew factor 0.5 gives a roughly logarithmic feel on the knob
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ParamID::LpfFreq, ParamVersion::LpfFreq}, "LPF Frequency",
        juce::NormalisableRange<float>(DSP::LpfMinHz, DSP::LpfMaxHz, 1.0f, 0.50f), DSP::LpfDefHz,
        juce::AudioParameterFloatAttributes{}
            .withLabel("Hz")
            .withStringFromValueFunction([](float v, int) {
                return v < 1000.0f ? juce::String(static_cast<int>(v + 0.5f)) + " Hz"
                                   : juce::String(v / 1000.0f, 2) + " kHz";
            })
            .withValueFromStringFunction([](const juce::String& s) {
                const float val = s.getFloatValue();
                return s.containsIgnoreCase("k") ? val * 1000.0f : val;
            })));

    // ── Filter slope ─────────────────────────────────────────────────────────
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID{ParamID::FilterSlope, ParamVersion::FilterSlope}, "Filter Slope",
        juce::StringArray{"12 dB/oct", "24 dB/oct"}, 0));

    return {params.begin(), params.end()};
}

//==============================================================================
// Constructor / Destructor
//==============================================================================
AutoMuteAudioProcessor::AutoMuteAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "AutoMuteState", createParameterLayout())
{
    // Cache typed parameter pointers once – avoids repeated dynamic_cast on the audio thread
    modeParam    = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(ParamID::Mode));
    hpfFreqParam = dynamic_cast<juce::AudioParameterFloat*>(apvts.getParameter(ParamID::HpfFreq));
    lpfFreqParam = dynamic_cast<juce::AudioParameterFloat*>(apvts.getParameter(ParamID::LpfFreq));
    filterSlopeParam =
        dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(ParamID::FilterSlope));

    // Ensure all parameters resolved correctly (will fire in debug builds only)
    jassert(modeParam != nullptr);
    jassert(hpfFreqParam != nullptr);
    jassert(lpfFreqParam != nullptr);
    jassert(filterSlopeParam != nullptr);
}

AutoMuteAudioProcessor::~AutoMuteAudioProcessor() {}

//==============================================================================
// Preparation
//==============================================================================
void AutoMuteAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    // Build a ProcessSpec for all DSP modules
    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = sampleRate;
    spec.maximumBlockSize = static_cast<juce::uint32>(samplesPerBlock);
    spec.numChannels      = static_cast<juce::uint32>(
        std::max(getTotalNumInputChannels(), getTotalNumOutputChannels()));

    // Prepare and clear all four filter stages
    for (auto* f : {&hpf1, &hpf2, &lpf1, &lpf2}) {
        f->prepare(spec);
        f->reset();
    }

    // Gain smoother: ramp time from DSP::GainRampSeconds, start in "open" state
    gainSmoother.reset(sampleRate, DSP::GainRampSeconds);
    gainSmoother.setCurrentAndTargetValue(1.0f);

    // Force coefficient update on the first processBlock call
    lastHpfFreq     = -1.0f;
    lastLpfFreq     = -1.0f;
    lastFilterSlope = -1;
    updateFilters();
}

void AutoMuteAudioProcessor::releaseResources()
{
    for (auto* f : {&hpf1, &hpf2, &lpf1, &lpf2})
        f->reset();
}

//==============================================================================
// Editor factory
//==============================================================================
juce::AudioProcessorEditor* AutoMuteAudioProcessor::createEditor()
{
    return new AutoMuteAudioProcessorEditor(*this);
}

//==============================================================================
// Bus layout validation
//==============================================================================
#ifndef JucePlugin_PreferredChannelConfigurations
bool AutoMuteAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    // Accept mono or stereo, provided in == out
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}
#endif

//==============================================================================
// Transport logic
//==============================================================================
bool AutoMuteAudioProcessor::calculateMutedState(bool isPlaying, bool isRecording,
                                                 TransportMode mode) noexcept
{
    // NOTE: some hosts set both isPlaying and isRecording during record;
    //       others only set isRecording.  We treat either as "transport running."

    switch (mode) {
    case TransportMode::Playback:
        // Default AutoMute behaviour – open during stop, muted during play/record
        return isPlaying || isRecording;

    case TransportMode::Record:
        // Useful for monitoring takes; only mutes during active recording
        return isRecording;

    case TransportMode::Inverse:
        // Mutes when transport is stopped; open during play/record
        return !(isPlaying || isRecording);

    default:
        jassertfalse;
        return false;
    }
}

//==============================================================================
// Filter coefficient update
//==============================================================================
void AutoMuteAudioProcessor::updateFilters() noexcept
{
    const float hpfFreq = hpfFreqParam->get();
    const float lpfFreq = lpfFreqParam->get();
    const int slope     = filterSlopeParam->getIndex();

    // Skip if nothing changed (protects against redundant work every block)
    if (juce::approximatelyEqual(hpfFreq, lastHpfFreq) &&
        juce::approximatelyEqual(lpfFreq, lastLpfFreq) && slope == lastFilterSlope)
        return;

    lastHpfFreq     = hpfFreq;
    lastLpfFreq     = lpfFreq;
    lastFilterSlope = slope;

    // Clamp to valid ranges (Nyquist guard for LPF)
    const float nyquist = static_cast<float>(currentSampleRate * 0.5 - 20.0);
    const float safeHpf = juce::jlimit(20.0f, 2000.0f, hpfFreq);
    const float safeLpf = juce::jlimit(1000.0f, nyquist, lpfFreq);

    auto configHpf = [&](juce::dsp::StateVariableTPTFilter<float>& f) {
        f.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        f.setCutoffFrequency(safeHpf);
        f.setResonance(DSP::ButterQ);
    };

    auto configLpf = [&](juce::dsp::StateVariableTPTFilter<float>& f) {
        f.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        f.setCutoffFrequency(safeLpf);
        f.setResonance(DSP::ButterQ);
    };

    configHpf(hpf1);
    configHpf(hpf2);
    configLpf(lpf1);
    configLpf(lpf2);
}

//==============================================================================
// Main DSP processing
//==============================================================================
void AutoMuteAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& /*midiMessages*/)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalIn  = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();

    // Clear output-only channels (safety, shouldn't normally be needed)
    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear(ch, 0, buffer.getNumSamples());

    // ── 1. Query host transport state ────────────────────────────────────────
    bool isPlaying   = false;
    bool isRecording = false;

    if (auto* ph = getPlayHead()) {
        // JUCE 7 Optional<PositionInfo> API
        if (auto pos = ph->getPosition()) {
            isPlaying = pos->getIsPlaying();

            // getIsRecording() returns bool directly in both JUCE 7 and 8.
            // Hosts that don’t expose record state return false; the mode
            // logic handles that correctly without a special fallback.
            isRecording = pos->getIsRecording();
        }
    }

    // ── 2. Compute target mute state ─────────────────────────────────────────
    const auto mode = static_cast<TransportMode>(modeParam->getIndex());
    bool shouldMute = calculateMutedState(isPlaying, isRecording, mode);

    // Talkback: momentary inversion of current state
    if (talkbackActive.load(std::memory_order_relaxed))
        shouldMute = !shouldMute;

    // Publish for UI polling (relaxed – UI reads can tolerate 1-block latency)
    currentlyMuted.store(shouldMute, std::memory_order_relaxed);

    // Update smoother target (takes effect per-sample below)
    gainSmoother.setTargetValue(shouldMute ? 0.0f : 1.0f);

    // ── 3. Update filter coefficients if params changed ──────────────────────
    updateFilters();

    // ── 4. DSP chain: HPF → LPF → Gain ───────────────────────────────────────
    // Filters applied unconditionally (always active, independent of mute state)
    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> ctx(block);

    const bool use24dB = (filterSlopeParam->getIndex() == 1);

    hpf1.process(ctx);
    if (use24dB)
        hpf2.process(ctx);

    lpf1.process(ctx);
    if (use24dB)
        lpf2.process(ctx);

    // Apply smoothed gain sample-by-sample to avoid zipper noise
    auto* const* data  = buffer.getArrayOfWritePointers();
    const int nSamples = buffer.getNumSamples();

    for (int s = 0; s < nSamples; ++s) {
        const float g = gainSmoother.getNextValue();
        for (int ch = 0; ch < totalIn; ++ch)
            data[ch][s] *= g;
    }
}

//==============================================================================
// State persistence
//==============================================================================
void AutoMuteAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void AutoMuteAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(apvts.state.getType()))
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

//==============================================================================
// Plugin entry point (required by every JUCE plugin)
//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AutoMuteAudioProcessor();
}