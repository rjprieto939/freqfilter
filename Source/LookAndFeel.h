#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ffui
{
    // Paleta
    const juce::Colour bgTop      { 0xff1d2638 };
    const juce::Colour bgBottom   { 0xff0e131c };
    const juce::Colour panel      { 0xff151b26 };
    const juce::Colour bar        { 0xff10151e };
    const juce::Colour grid       { 0xff2a3447 };
    const juce::Colour gridText   { 0xff6f7a8e };
    const juce::Colour text       { 0xffc9d1de };
    const juce::Colour gold       { 0xfff3b82d };
    const juce::Colour preSpec    { 0xff8a93a3 };
    const juce::Colour postSpec   { 0xffd77a8c };

    inline juce::Colour bandColour (int b)
    {
        static const juce::Colour c[] = {
            juce::Colour (0xff4fa3f7), juce::Colour (0xff7ed957), juce::Colour (0xfff2c14e), juce::Colour (0xffef6f6c),
            juce::Colour (0xffb784f5), juce::Colour (0xff4fd6c9), juce::Colour (0xfff58fd0), juce::Colour (0xfff59b42) };
        return c[b % 8];
    }

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1f2735));
            setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff364157));
            setColour (juce::ComboBox::textColourId, text);
            setColour (juce::ComboBox::arrowColourId, gridText);
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a2130));
            setColour (juce::PopupMenu::textColourId, text);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, gold.withAlpha (0.25f));
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
            setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1f2735));
            setColour (juce::TextButton::buttonOnColourId, gold.withAlpha (0.85f));
            setColour (juce::TextButton::textColourOffId, text);
            setColour (juce::TextButton::textColourOnId, juce::Colours::black);
            setColour (juce::Slider::textBoxTextColourId, text);
            setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
            setColour (juce::Label::textColourId, text);
            setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff1a2130));
        }

        juce::Font getComboBoxFont (juce::ComboBox&) override             { return juce::FontOptions (13.0f); }
        juce::Font getPopupMenuFont() override                            { return juce::FontOptions (14.0f); }
        juce::Font getTextButtonFont (juce::TextButton&, int h) override   { return juce::FontOptions (juce::jmin (13.0f, h * 0.6f)); }

        void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                               float startA, float endA, juce::Slider& s) override
        {
            using namespace juce;
            auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
            const float r  = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
            const auto c   = bounds.getCentre();
            const float angle = startA + pos * (endA - startA);
            const auto accent = s.findColour (Slider::rotarySliderFillColourId);
            const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);

            // Pista
            Path track;
            track.addCentredArc (c.x, c.y, r - 2, r - 2, 0, startA, endA, true);
            g.setColour (Colour (0xff0b0f16));
            g.strokePath (track, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));

            // Arco de valor
            const float from = bipolar ? (startA + endA) * 0.5f : startA;
            Path arc;
            arc.addCentredArc (c.x, c.y, r - 2, r - 2, 0, jmin (from, angle), jmax (from, angle), true);
            g.setColour (accent);
            g.strokePath (arc, PathStrokeType (3.0f, PathStrokeType::curved, PathStrokeType::rounded));

            // Cuerpo metálico
            const float kr = r - 8.0f;
            ColourGradient body (Colour (0xffe9ecef), c.x - kr * 0.5f, c.y - kr * 0.7f,
                                 Colour (0xff6f757e), c.x + kr * 0.4f, c.y + kr, true);
            g.setGradientFill (body);
            g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
            g.setColour (Colour (0xff2b3039));
            g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.2f);

            // Indicador
            Path p;
            p.addRoundedRectangle (-1.6f, -kr + 2.0f, 3.2f, kr * 0.55f, 1.5f);
            g.setColour (Colour (0xff1b1f26));
            g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
        }

        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float, float, float,
                               juce::Slider::SliderStyle style, juce::Slider& s) override
        {
            if (style == juce::Slider::LinearBar)
            {
                auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (0.5f);
                g.setColour (juce::Colour (0xff1f2735));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (s.isMouseOverOrDragging() ? gold.withAlpha (0.6f) : juce::Colour (0xff364157));
                g.drawRoundedRectangle (r, 3.0f, 1.0f);
                return;
            }
            LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, 0, 0, 0, style, s);
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool over, bool down) override
        {
            auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            auto c = b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId) : bg;
            if (over) c = c.brighter (0.12f);
            if (down) c = c.darker (0.1f);
            g.setColour (c);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (juce::Colour (0xff364157));
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
        }
    };
}
