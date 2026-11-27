#include "PluginEditor.h"

using namespace juce;

namespace
{
    constexpr int kTopH = 40, kBottomH = 28, kMeterW = 30;
}

//==============================================================================
BandPanel::BandPanel (FreqFilterProcessor& p) : proc (p)
{
    auto setupKnob = [this] (Slider& s, Label& l, const String& name)
    {
        s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 16);
        s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        s.setVelocityBasedMode (false);
        s.setMouseDragSensitivity (220);
        addAndMakeVisible (s);
        l.setText (name, dontSendNotification);
        l.setJustificationType (Justification::centred);
        l.setFont (FontOptions (11.0f, Font::bold));
        l.setColour (Label::textColourId, ffui::gridText.brighter (0.3f));
        addAndMakeVisible (l);
    };
    setupKnob (freq, freqL, "FREQ");
    setupKnob (gain, gainL, "GAIN");
    setupKnob (q, qL, "Q");
    gain.getProperties().set ("bipolar", true);

    for (auto* t : ff::kTypeNames)   type.addItem (t, type.getNumItems() + 1);
    for (auto* s : ff::kSlopeNames)  slope.addItem (s, slope.getNumItems() + 1);
    for (auto* s : ff::kStereoNames) stereo.addItem (s, stereo.getNumItems() + 1);
    type.setTooltip ("Filter shape");
    slope.setTooltip ("Slope (cuts / band pass)");
    stereo.setTooltip ("Stereo placement");
    addAndMakeVisible (type);
    addAndMakeVisible (slope);
    addAndMakeVisible (stereo);

    bypass.setClickingTogglesState (true);
    bypass.setTooltip ("Bypass band");
    remove.setTooltip ("Delete band");
    addAndMakeVisible (bypass);
    addAndMakeVisible (remove);

    remove.onClick = [this]
    {
        if (band < 0) return;
        proc.undoManager.beginNewTransaction ("Delete band");
        if (auto* prm = proc.apvts.getParameter (FreqFilterProcessor::pid (band, "used")))
            prm->setValueNotifyingHost (0.0f);
    };
    type.onChange = [this] { updateEnablement(); };
}

void BandPanel::setBand (int b)
{
    if (b == band) return;
    freqA.reset(); gainA.reset(); qA.reset(); typeA.reset(); slopeA.reset(); stereoA.reset(); bypassA.reset();
    band = b;
    if (b < 0) return;

    auto& st = proc.apvts;
    freqA   = std::make_unique<SA> (st, FreqFilterProcessor::pid (b, "freq"), freq);
    gainA   = std::make_unique<SA> (st, FreqFilterProcessor::pid (b, "gain"), gain);
    qA      = std::make_unique<SA> (st, FreqFilterProcessor::pid (b, "q"), q);
    typeA   = std::make_unique<CA> (st, FreqFilterProcessor::pid (b, "type"), type);
    slopeA  = std::make_unique<CA> (st, FreqFilterProcessor::pid (b, "slope"), slope);
    stereoA = std::make_unique<CA> (st, FreqFilterProcessor::pid (b, "stereo"), stereo);
    bypassA = std::make_unique<BA> (st, FreqFilterProcessor::pid (b, "bypass"), bypass);

    gain.setDoubleClickReturnValue (true, 0.0);
    q.setDoubleClickReturnValue (true, 1.0);

    const auto col = ffui::bandColour (b);
    for (auto* s : { &freq, &gain, &q })
        s->setColour (Slider::rotarySliderFillColourId, col);
    bypass.setColour (TextButton::buttonOnColourId, Colour (0xff3a4254));
    updateEnablement();
    repaint();
}

void BandPanel::updateEnablement()
{
    if (band < 0) return;
    const auto t = (ff::FilterType) type.getSelectedItemIndex();
    gain.setEnabled (ff::typeHasGain (t));
    gain.setAlpha (ff::typeHasGain (t) ? 1.0f : 0.35f);
    slope.setEnabled (ff::typeHasSlope (t));
    bypass.setButtonText (bypass.getToggleState() ? "OFF" : "ON");
}

void BandPanel::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (0xe8121823));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (band >= 0 ? ffui::bandColour (band).withAlpha (0.55f) : Colour (0xff364157));
    g.drawRoundedRectangle (r, 8.0f, 1.2f);

    if (band >= 0)
    {
        g.setColour (ffui::bandColour (band));
        g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText ("BAND " + String (band + 1), getLocalBounds().removeFromTop (20).withTrimmedLeft (12), Justification::centredLeft);
    }
    bypass.setButtonText (bypass.getToggleState() ? "OFF" : "ON");
}

void BandPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    remove.setBounds (getWidth() - 28, 6, 20, 18);

    r.removeFromTop (16);
    auto left = r.removeFromLeft (120);
    const int h = 21, gap = 4;
    bypass.setBounds (left.removeFromTop (h).withWidth (44));
    left.removeFromTop (gap);
    type.setBounds (left.removeFromTop (h));
    left.removeFromTop (gap);
    slope.setBounds (left.removeFromTop (h));
    left.removeFromTop (gap);
    stereo.setBounds (left.removeFromTop (h));

    r.removeFromLeft (8);
    const int kw = r.getWidth() / 3;
    for (auto [s, l] : { std::pair<Slider*, Label*> { &freq, &freqL }, { &gain, &gainL }, { &q, &qL } })
    {
        auto c = r.removeFromLeft (kw);
        l->setBounds (c.removeFromBottom (14));
        s->setBounds (c);
    }
}

//==============================================================================
void OutputMeter::timerCallback()
{
    const float in[2] = { proc.peakL.exchange (0.0f), proc.peakR.exchange (0.0f) };
    for (int c = 0; c < 2; ++c)
    {
        const float db = Decibels::gainToDecibels (in[c], -100.0f);
        levels[c] = db > levels[c] ? db : jmax (-100.0f, levels[c] - 1.5f);
        if (db >= holds[c]) { holds[c] = db; holdTimer[c] = 45; }
        else if (--holdTimer[c] <= 0) holds[c] = jmax (-100.0f, holds[c] - 1.0f);
    }
    repaint();
}

void OutputMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (5, 8);
    g.setColour (Colour (0xff0a0e14));
    g.fillRoundedRectangle (r.expanded (2), 2);

    auto toY = [&] (float db) { return jmap (jlimit (-60.0f, 6.0f, db), 6.0f, -60.0f, r.getY(), r.getBottom()); };
    const float bw = (r.getWidth() - 2) / 2;

    for (int c = 0; c < 2; ++c)
    {
        auto bar = Rectangle<float> (r.getX() + c * (bw + 2), r.getY(), bw, r.getHeight());
        const float y = toY (levels[c]);
        ColourGradient grad (Colour (0xffff4b3e), 0, toY (6), Colour (0xff3ccf56), 0, toY (-60), false);
        grad.addColour (6.0 / 66.0, Colour (0xffffd23c));
        grad.addColour (18.0 / 66.0, Colour (0xffd6e83a));
        g.setGradientFill (grad);
        g.fillRect (bar.withTop (y));
        g.setColour (holds[c] > 0 ? Colour (0xffff4b3e) : Colours::white.withAlpha (0.7f));
        g.fillRect (bar.getX(), toY (holds[c]), bw, 1.5f);
    }

    g.setColour (Colours::black.withAlpha (0.35f));
    for (int db = 0; db >= -60; db -= 6)
        g.drawHorizontalLine (roundToInt (toY ((float) db)), r.getX(), r.getRight());
}

//==============================================================================
FreqFilterEditor::FreqFilterEditor (FreqFilterProcessor& p)
    : AudioProcessorEditor (p), proc (p), display (p), panel (p), meter (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (display);
    addChildComponent (panel);
    addAndMakeVisible (meter);

    display.onSelectionChanged = [this] (int b)
    {
        panel.setBand (b);
        panel.setVisible (b >= 0);
        layoutPanel();
    };

    undoBtn.setTooltip ("Undo");
    redoBtn.setTooltip ("Redo");
    undoBtn.onClick = [this] { proc.undoManager.undo(); };
    redoBtn.onClick = [this] { proc.undoManager.redo(); };
    addAndMakeVisible (undoBtn);
    addAndMakeVisible (redoBtn);

    rangeBox.addItemList ({ "3 dB", "6 dB", "12 dB", "30 dB" }, 1);
    const int ranges[] = { 3, 6, 12, 30 };
    const int curRange = (int) proc.apvts.state.getProperty ("displayRange", 12);
    for (int i = 0; i < 4; ++i) if (ranges[i] == curRange) rangeBox.setSelectedItemIndex (i, dontSendNotification);
    rangeBox.setTooltip ("Display range");
    rangeBox.onChange = [this]
    {
        const int rr[] = { 3, 6, 12, 30 };
        proc.apvts.state.setProperty ("displayRange", rr[jmax (0, rangeBox.getSelectedItemIndex())], nullptr);
        display.repaint();
    };
    addAndMakeVisible (rangeBox);

    analyzerBox.addItemList ({ "Analyzer: Off", "Analyzer: Pre", "Analyzer: Post", "Analyzer: Pre+Post" }, 1);
    analyzerBox.setSelectedItemIndex ((int) proc.apvts.state.getProperty ("analyzer", 3), dontSendNotification);
    analyzerBox.onChange = [this] { proc.apvts.state.setProperty ("analyzer", analyzerBox.getSelectedItemIndex(), nullptr); };
    addAndMakeVisible (analyzerBox);

    for (auto* s : { &outGain, &gainScale })
    {
        s->setSliderStyle (Slider::LinearBar);
        s->setTextBoxStyle (Slider::TextBoxLeft, false, 70, 20);
        s->setMouseDragSensitivity (300);
        addAndMakeVisible (s);
    }
    outGain.setTooltip ("Output gain (drag / double-click = 0 dB)");
    gainScale.setTooltip ("Gain scale: scales all band gains (double-click = 100%)");
    outA   = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "output", outGain);
    scaleA = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "scale", gainScale);
    outGain.setDoubleClickReturnValue (true, 0.0);
    gainScale.setDoubleClickReturnValue (true, 100.0);
    outGain.textFromValueFunction   = [] (double v) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; };
    gainScale.textFromValueFunction = [] (double v) { return String (roundToInt (v)) + "%"; };
    outGain.updateText();
    gainScale.updateText();

    setResizable (true, true);
    setResizeLimits (780, 440, 1920, 1100);
    setSize (980, 560);
    startTimerHz (15);
}

FreqFilterEditor::~FreqFilterEditor()
{
    setLookAndFeel (nullptr);
}

void FreqFilterEditor::timerCallback()
{
    const int sel = display.getSelectedBand();
    if (sel >= 0 && ! proc.isBandUsed (sel))
        display.setSelectedBand (-1);
    undoBtn.setEnabled (proc.undoManager.canUndo());
    redoBtn.setEnabled (proc.undoManager.canRedo());
}

void FreqFilterEditor::paint (Graphics& g)
{
    g.fillAll (ffui::bar);

    // Barra superior
    auto top = getLocalBounds().removeFromTop (kTopH).toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff262f40), 0, 0, Colour (0xff161c27), 0, (float) kTopH, false));
    g.fillRect (top);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawHorizontalLine (kTopH - 1, 0, (float) getWidth());

    // Logo: icono de rejilla + texto
    const float ix = 14, iy = top.getCentreY() - 9;
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
        {
            g.setColour ((r + c) % 3 == 0 ? ffui::gold : ffui::text.withAlpha (0.75f));
            g.fillRect (ix + c * 5.0f, iy + r * 5.0f, 3.0f, 3.0f);
        }

    g.setColour (ffui::text);
    g.setFont (FontOptions (21.0f));
    g.drawText ("freq", Rectangle<float> (42, 0, 50, top.getHeight()), Justification::centredLeft);
    g.setFont (FontOptions (21.0f, Font::bold));
    g.setColour (Colours::white);
    g.drawText ("filter", Rectangle<float> (81, 0, 60, top.getHeight()), Justification::centredLeft);
    g.setColour (ffui::gold);
    g.setFont (FontOptions (13.0f, Font::bold));
    g.drawText ("EQ", Rectangle<float> (136, 4, 30, 16), Justification::centredLeft);

    // Barra inferior
    auto bottom = getLocalBounds().removeFromBottom (kBottomH);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawHorizontalLine (bottom.getY(), 0, (float) getWidth());
    g.setColour (ffui::gridText);
    g.setFont (FontOptions (12.0f));
    g.drawText ("Zero Latency", bottom.withTrimmedLeft (12).withWidth (120), Justification::centredLeft);
    g.drawText ("Scale", Rectangle<int> (gainScale.getX() - 42, bottom.getY(), 38, bottom.getHeight()), Justification::centredRight);
    g.drawText ("Output", Rectangle<int> (outGain.getX() - 50, bottom.getY(), 46, bottom.getHeight()), Justification::centredRight);
}

void FreqFilterEditor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (kTopH);
    auto bottom = r.removeFromBottom (kBottomH);

    auto tr = top.reduced (8, 8);
    tr.removeFromLeft (200);
    undoBtn.setBounds (tr.removeFromLeft (26));
    tr.removeFromLeft (4);
    redoBtn.setBounds (tr.removeFromLeft (26));
    rangeBox.setBounds (tr.removeFromRight (78));

    meter.setBounds (r.removeFromRight (kMeterW));
    display.setBounds (r);

    auto br = bottom.reduced (6, 4);
    outGain.setBounds (br.removeFromRight (76));
    br.removeFromRight (60);
    gainScale.setBounds (br.removeFromRight (60));
    br.removeFromRight (50);
    analyzerBox.setBounds (br.removeFromRight (150));

    layoutPanel();
}

void FreqFilterEditor::layoutPanel()
{
    const auto area = display.getBounds();
    const int w = jmin (490, area.getWidth() - 40), h = 128;
    panel.setBounds (area.getCentreX() - w / 2, area.getBottom() - h - 26, w, h);
}
