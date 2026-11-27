#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "FilterDesign.h"

/** FIFO sin bloqueos para enviar audio (mono) del hilo de audio al analizador. */
class AnalyzerFifo
{
public:
    void push (const float* data, int n)
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (n, s1, n1, s2, n2);
        if (n1 > 0) std::copy (data, data + n1, buffer.begin() + s1);
        if (n2 > 0) std::copy (data + n1, data + n1 + n2, buffer.begin() + s2);
        fifo.finishedWrite (n1 + n2);
    }

    int pull (float* dest, int maxN)
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (maxN, s1, n1, s2, n2);
        if (n1 > 0) std::copy (buffer.begin() + s1, buffer.begin() + s1 + n1, dest);
        if (n2 > 0) std::copy (buffer.begin() + s2, buffer.begin() + s2 + n2, dest + n1);
        fifo.finishedRead (n1 + n2);
        return n1 + n2;
    }

private:
    static constexpr int size = 1 << 15;
    juce::AbstractFifo fifo { size };
    std::vector<float> buffer = std::vector<float> (size, 0.0f);
};

class FreqFilterProcessor : public juce::AudioProcessor
{
public:
    FreqFilterProcessor();
    ~FreqFilterProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::String pid (int band, const char* name) { return "b" + juce::String (band + 1) + "_" + name; }

    /** Lee los parámetros actuales de una banda (para la pantalla). */
    ff::BandParams getBandParams (int band) const;
    bool isBandUsed (int band) const     { return bandPtrs[(size_t) band].used->load() > 0.5f; }
    bool isBandBypassed (int band) const { return bandPtrs[(size_t) band].bypass->load() > 0.5f; }
    float getGainScale() const           { return gainScale->load() / 100.0f; }

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;

    AnalyzerFifo preFifo, postFifo;
    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<float> peakL { 0.0f }, peakR { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    struct BandPtrs
    {
        std::atomic<float>* used = nullptr;
        std::atomic<float>* bypass = nullptr;
        std::atomic<float>* type = nullptr;
        std::atomic<float>* freq = nullptr;
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* q = nullptr;
        std::atomic<float>* slope = nullptr;
        std::atomic<float>* stereo = nullptr;
    };

    struct BandDSP
    {
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freq, q;
        juce::SmoothedValue<float> gain, mix;
        ff::FilterType type = ff::FilterType::Bell;
        int slope = 1;
        int stereo = 0;
        ff::Cascade cascade;
        double state[2][ff::kMaxSections][2] {};   // [canal][sección][z1,z2]
        bool dirty = true;

        void reset() { std::memset (state, 0, sizeof (state)); }

        inline double tick (int ch, double x)
        {
            for (int i = 0; i < cascade.num; ++i)
            {
                const auto& c = cascade.s[(size_t) i];
                double* z = state[ch][i];
                const double y = c.b0 * x + z[0];
                z[0] = c.b1 * x - c.a1 * y + z[1];
                z[1] = c.b2 * x - c.a2 * y;
                x = y;
            }
            return x;
        }
    };

    void updateBand (int b, int numSamples);
    void processBand (BandDSP& d, float* l, float* r, int n);

    std::array<BandPtrs, ff::kNumBands> bandPtrs;
    std::array<BandDSP, ff::kNumBands> bands;
    std::atomic<float>* outGain = nullptr;
    std::atomic<float>* gainScale = nullptr;
    juce::SmoothedValue<float> outGainSmoothed;
    std::vector<float> monoScratch;
    double sr = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FreqFilterProcessor)
};
