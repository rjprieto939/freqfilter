#pragma once

#include "PluginProcessor.h"
#include "LookAndFeel.h"

/** Pantalla principal: rejilla, analizador de espectro, curvas de EQ y nodos arrastrables. */
class EQDisplay : public juce::Component, private juce::Timer
{
public:
    explicit EQDisplay (FreqFilterProcessor&);
    ~EQDisplay() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    int  getSelectedBand() const { return selected; }
    void setSelectedBand (int b);
    std::function<void (int)> onSelectionChanged;

    /** Zona reservada abajo (panel flotante), para no tapar etiquetas. */
    juce::Rectangle<float> plotArea() const;

    static constexpr float kMinHz = 10.0f, kMaxHz = 30000.0f;

private:
    void timerCallback() override;

    float freqToX (float f) const;
    float xToFreq (float x) const;
    float dbToY (float db) const;
    float yToDb (float y) const;
    float specDbToY (float db) const;
    float displayRange() const;

    juce::Point<float> nodePosition (int band) const;
    int  hitTestNode (juce::Point<float> p) const;
    void setParam (int band, const char* name, float value);
    juce::RangedAudioParameter* param (int band, const char* name) const;
    void createBandAt (juce::Point<float> p);
    void showBandMenu (int band);

    void processAnalyzer (AnalyzerFifo& fifo, std::vector<float>& ring, int& ringPos, std::vector<float>& outDb);
    juce::Path makeSpectrumPath (const std::vector<float>& db, bool closed) const;

    FreqFilterProcessor& proc;

    // Analizador
    static constexpr int fftOrder = 13, fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> preRing, postRing, fftData, preDb, postDb, pullBuf;
    int preRingPos = 0, postRingPos = 0;

    int selected = -1, hovered = -1, dragging = -1;
    bool draggingQ = false;
    juce::Point<float> dragStart;
    float startFreqX = 0, startY = 0, startQ = 1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EQDisplay)
};
