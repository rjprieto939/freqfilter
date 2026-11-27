#pragma once

#include "PluginProcessor.h"
#include "EQDisplay.h"
#include "LookAndFeel.h"

/** Panel flotante con los controles de la banda seleccionada. */
class BandPanel : public juce::Component
{
public:
    explicit BandPanel (FreqFilterProcessor&);
    void setBand (int band);
    int  getBand() const { return band; }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void updateEnablement();

    FreqFilterProcessor& proc;
    int band = -1;

    juce::Slider freq, gain, q;
    juce::Label freqL, gainL, qL;
    juce::ComboBox type, slope, stereo;
    juce::TextButton bypass { "ON" }, remove { "X" };

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> freqA, gainA, qA;
    std::unique_ptr<CA> typeA, slopeA, stereoA;
    std::unique_ptr<BA> bypassA;
};

/** Medidor de salida estéreo. */
class OutputMeter : public juce::Component, private juce::Timer
{
public:
    explicit OutputMeter (FreqFilterProcessor& p) : proc (p) { startTimerHz (30); }
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    FreqFilterProcessor& proc;
    float levels[2] { -100.0f, -100.0f }, holds[2] { -100.0f, -100.0f };
    int holdTimer[2] {};
};

class FreqFilterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FreqFilterEditor (FreqFilterProcessor&);
    ~FreqFilterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void layoutPanel();

    FreqFilterProcessor& proc;
    ffui::LookAndFeel lnf;

    EQDisplay display;
    BandPanel panel;
    OutputMeter meter;

    juce::TextButton undoBtn { "<" }, redoBtn { ">" };
    juce::ComboBox rangeBox, analyzerBox;
    juce::Slider outGain, gainScale;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outA, scaleA;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FreqFilterEditor)
};
