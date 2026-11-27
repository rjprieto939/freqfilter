#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float kDefaultFreqs[ff::kNumBands] = { 50.f, 120.f, 300.f, 700.f, 1500.f, 3000.f, 6000.f, 12000.f };
    constexpr int kSubBlock = 32;
}

juce::AudioProcessorValueTreeState::ParameterLayout FreqFilterProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto freqRange = NormalisableRange<float> (10.0f, 30000.0f,
        [] (float s, float e, float v) { return s * std::pow (e / s, v); },
        [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
        [] (float s, float e, float v) { return jlimit (s, e, v); });

    auto qRange = NormalisableRange<float> (0.025f, 40.0f,
        [] (float s, float e, float v) { return s * std::pow (e / s, v); },
        [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
        [] (float s, float e, float v) { return jlimit (s, e, v); });

    auto freqAttr = AudioParameterFloatAttributes().withLabel ("Hz")
        .withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (v, 1) + " Hz"; });
    auto gainAttr = AudioParameterFloatAttributes().withLabel ("dB")
        .withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " dB"; });
    auto qAttr = AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return String (v, 3); });

    StringArray types, slopes, stereo;
    for (auto* t : ff::kTypeNames)   types.add (t);
    for (auto* s : ff::kSlopeNames)  slopes.add (s);
    for (auto* s : ff::kStereoNames) stereo.add (s);

    for (int b = 0; b < ff::kNumBands; ++b)
    {
        const String n = "Band " + String (b + 1) + " ";
        auto group = std::make_unique<AudioProcessorParameterGroup> ("band" + String (b + 1), n.trim(), "|");
        group->addChild (std::make_unique<AudioParameterBool>   (ParameterID { pid (b, "used"), 1 },   n + "Active", false));
        group->addChild (std::make_unique<AudioParameterBool>   (ParameterID { pid (b, "bypass"), 1 }, n + "Bypass", false));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { pid (b, "type"), 1 },   n + "Shape", types, 0));
        group->addChild (std::make_unique<AudioParameterFloat>  (ParameterID { pid (b, "freq"), 1 },   n + "Frequency", freqRange, kDefaultFreqs[b], freqAttr));
        group->addChild (std::make_unique<AudioParameterFloat>  (ParameterID { pid (b, "gain"), 1 },   n + "Gain", NormalisableRange<float> (-30.0f, 30.0f, 0.01f), 0.0f, gainAttr));
        group->addChild (std::make_unique<AudioParameterFloat>  (ParameterID { pid (b, "q"), 1 },      n + "Q", qRange, 1.0f, qAttr));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { pid (b, "slope"), 1 },  n + "Slope", slopes, 1));
        group->addChild (std::make_unique<AudioParameterChoice> (ParameterID { pid (b, "stereo"), 1 }, n + "Stereo Placement", stereo, 0));
        layout.add (std::move (group));
    }

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output Gain",
                                                      NormalisableRange<float> (-36.0f, 36.0f, 0.01f), 0.0f, gainAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "scale", 1 }, "Gain Scale",
                                                      NormalisableRange<float> (0.0f, 200.0f, 0.1f), 100.0f,
                                                      AudioParameterFloatAttributes().withLabel ("%")));
    return layout;
}

FreqFilterProcessor::FreqFilterProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "FreqFilter", createLayout())
{
    for (int b = 0; b < ff::kNumBands; ++b)
    {
        auto& p = bandPtrs[(size_t) b];
        p.used   = apvts.getRawParameterValue (pid (b, "used"));
        p.bypass = apvts.getRawParameterValue (pid (b, "bypass"));
        p.type   = apvts.getRawParameterValue (pid (b, "type"));
        p.freq   = apvts.getRawParameterValue (pid (b, "freq"));
        p.gain   = apvts.getRawParameterValue (pid (b, "gain"));
        p.q      = apvts.getRawParameterValue (pid (b, "q"));
        p.slope  = apvts.getRawParameterValue (pid (b, "slope"));
        p.stereo = apvts.getRawParameterValue (pid (b, "stereo"));
    }
    outGain   = apvts.getRawParameterValue ("output");
    gainScale = apvts.getRawParameterValue ("scale");

    apvts.state.setProperty ("displayRange", 12, nullptr);
    apvts.state.setProperty ("analyzer", 3, nullptr);
}

ff::BandParams FreqFilterProcessor::getBandParams (int b) const
{
    const auto& p = bandPtrs[(size_t) b];
    ff::BandParams bp;
    bp.type       = (ff::FilterType) (int) p.type->load();
    bp.freq       = p.freq->load();
    bp.gainDb     = p.gain->load() * getGainScale();
    bp.q          = p.q->load();
    bp.slopeIndex = (int) p.slope->load();
    return bp;
}

bool FreqFilterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void FreqFilterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    currentSampleRate = sampleRate;
    monoScratch.assign ((size_t) juce::jmax (samplesPerBlock, 4096), 0.0f);

    for (int b = 0; b < ff::kNumBands; ++b)
    {
        auto& d = bands[(size_t) b];
        const auto& p = bandPtrs[(size_t) b];
        d.freq.reset (sampleRate, 0.05);
        d.q.reset (sampleRate, 0.05);
        d.gain.reset (sampleRate, 0.05);
        d.mix.reset (sampleRate, 0.02);
        d.freq.setCurrentAndTargetValue (p.freq->load());
        d.q.setCurrentAndTargetValue (p.q->load());
        d.gain.setCurrentAndTargetValue (p.gain->load() * getGainScale());
        d.mix.setCurrentAndTargetValue ((p.used->load() > 0.5f && p.bypass->load() < 0.5f) ? 1.0f : 0.0f);
        d.type   = (ff::FilterType) (int) p.type->load();
        d.slope  = (int) p.slope->load();
        d.stereo = (int) p.stereo->load();
        d.dirty  = true;
        d.reset();
    }

    outGainSmoothed.reset (sampleRate, 0.05);
    outGainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outGain->load()));
}

void FreqFilterProcessor::updateBand (int b, int n)
{
    auto& d = bands[(size_t) b];
    const auto& p = bandPtrs[(size_t) b];

    const bool active = p.used->load() > 0.5f && p.bypass->load() < 0.5f;
    d.mix.setTargetValue (active ? 1.0f : 0.0f);

    const auto type  = (ff::FilterType) (int) p.type->load();
    const int slope  = (int) p.slope->load();
    const int stereo = (int) p.stereo->load();

    if (type != d.type || slope != d.slope)
    {
        d.type = type; d.slope = slope; d.dirty = true;
        d.reset();
    }
    if (stereo != d.stereo)
    {
        d.stereo = stereo;
        d.reset();
    }

    d.freq.setTargetValue (juce::jlimit (10.0f, (float) (sr * 0.49), p.freq->load()));
    d.q.setTargetValue (p.q->load());
    d.gain.setTargetValue (p.gain->load() * getGainScale());

    // Banda apagada del todo: saltar al valor final para no "barrer" al encenderla
    if (! active && ! d.mix.isSmoothing())
    {
        d.freq.setCurrentAndTargetValue (d.freq.getTargetValue());
        d.q.setCurrentAndTargetValue (d.q.getTargetValue());
        d.gain.setCurrentAndTargetValue (d.gain.getTargetValue());
        d.reset();
        d.dirty = true;
        return;
    }

    if (d.freq.isSmoothing() || d.q.isSmoothing() || d.gain.isSmoothing())
    {
        d.freq.skip (n); d.q.skip (n); d.gain.skip (n);
        d.dirty = true;
    }

    if (d.dirty)
    {
        ff::BandParams bp;
        bp.type = d.type; bp.slopeIndex = d.slope;
        bp.freq = d.freq.getCurrentValue();
        bp.q = d.q.getCurrentValue();
        bp.gainDb = d.gain.getCurrentValue();
        d.cascade = ff::design (bp, sr);
        d.dirty = false;
    }
}

void FreqFilterProcessor::processBand (BandDSP& d, float* l, float* r, int n)
{
    const auto mode = (ff::StereoMode) d.stereo;

    for (int i = 0; i < n; ++i)
    {
        const float m = d.mix.getNextValue();
        if (m <= 0.0f) continue;

        if (r == nullptr)   // mono
        {
            const double y = d.tick (0, l[i]);
            l[i] += (float) (m * (y - l[i]));
            continue;
        }

        switch (mode)
        {
            case ff::StereoMode::Stereo:
            {
                const double yl = d.tick (0, l[i]), yr = d.tick (1, r[i]);
                l[i] += (float) (m * (yl - l[i]));
                r[i] += (float) (m * (yr - r[i]));
                break;
            }
            case ff::StereoMode::Left:  { const double y = d.tick (0, l[i]); l[i] += (float) (m * (y - l[i])); break; }
            case ff::StereoMode::Right: { const double y = d.tick (1, r[i]); r[i] += (float) (m * (y - r[i])); break; }
            case ff::StereoMode::Mid:
            case ff::StereoMode::Side:
            {
                double mid = 0.5 * ((double) l[i] + r[i]), side = 0.5 * ((double) l[i] - r[i]);
                if (mode == ff::StereoMode::Mid) mid  += m * (d.tick (0, mid)  - mid);
                else                             side += m * (d.tick (0, side) - side);
                l[i] = (float) (mid + side);
                r[i] = (float) (mid - side);
                break;
            }
        }
    }
}

void FreqFilterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (getTotalNumInputChannels(), 2);
    for (int ch = numCh; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    const int total = buffer.getNumSamples();
    if (numCh == 0 || total == 0) return;

    float* l = buffer.getWritePointer (0);
    float* r = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    auto pushMono = [&] (AnalyzerFifo& fifo)
    {
        for (int pos = 0; pos < total;)
        {
            const int n = juce::jmin ((int) monoScratch.size(), total - pos);
            for (int i = 0; i < n; ++i)
                monoScratch[(size_t) i] = r != nullptr ? 0.5f * (l[pos + i] + r[pos + i]) : l[pos + i];
            fifo.push (monoScratch.data(), n);
            pos += n;
        }
    };

    pushMono (preFifo);

    for (int pos = 0; pos < total; pos += kSubBlock)
    {
        const int n = juce::jmin (kSubBlock, total - pos);
        for (int b = 0; b < ff::kNumBands; ++b)
        {
            updateBand (b, n);
            auto& d = bands[(size_t) b];
            if (d.mix.getCurrentValue() > 0.0f || d.mix.isSmoothing())
                processBand (d, l + pos, r != nullptr ? r + pos : nullptr, n);
        }
    }

    outGainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (outGain->load()));
    if (outGainSmoothed.isSmoothing())
    {
        for (int i = 0; i < total; ++i)
        {
            const float g = outGainSmoothed.getNextValue();
            l[i] *= g;
            if (r != nullptr) r[i] *= g;
        }
    }
    else
    {
        buffer.applyGain (0, total, outGainSmoothed.getCurrentValue());
        if (r != nullptr) buffer.applyGain (1, 0, total, outGainSmoothed.getCurrentValue());
    }

    pushMono (postFifo);

    const float pl = buffer.getMagnitude (0, 0, total);
    const float pr = r != nullptr ? buffer.getMagnitude (1, 0, total) : pl;
    if (pl > peakL.load()) peakL = pl;
    if (pr > peakR.load()) peakR = pr;
}

void FreqFilterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void FreqFilterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* FreqFilterProcessor::createEditor()
{
    return new FreqFilterEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FreqFilterProcessor();
}
