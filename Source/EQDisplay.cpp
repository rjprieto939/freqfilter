#include "EQDisplay.h"

using namespace juce;

namespace
{
    constexpr float kRightLabelW = 34.0f;
    constexpr float kBottomLabelH = 18.0f;
    constexpr float kSpecTopDb = 0.0f, kSpecBottomDb = -96.0f;

    String freqText (float f)
    {
        return f >= 1000.0f ? String (f / 1000.0f, f >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (f)) + " Hz";
    }
}

EQDisplay::EQDisplay (FreqFilterProcessor& p) : proc (p)
{
    preRing.assign (fftSize, 0.0f);
    postRing.assign (fftSize, 0.0f);
    fftData.assign (fftSize * 2, 0.0f);
    pullBuf.assign (1 << 15, 0.0f);
    setOpaque (true);
    startTimerHz (30);
}

EQDisplay::~EQDisplay() { stopTimer(); }

void EQDisplay::resized() {}

//==============================================================================
Rectangle<float> EQDisplay::plotArea() const
{
    return getLocalBounds().toFloat().withTrimmedRight (kRightLabelW).withTrimmedBottom (kBottomLabelH);
}

float EQDisplay::displayRange() const
{
    return (float) (int) proc.apvts.state.getProperty ("displayRange", 12);
}

float EQDisplay::freqToX (float f) const
{
    auto a = plotArea();
    return a.getX() + a.getWidth() * std::log (f / kMinHz) / std::log (kMaxHz / kMinHz);
}

float EQDisplay::xToFreq (float x) const
{
    auto a = plotArea();
    return kMinHz * std::pow (kMaxHz / kMinHz, (x - a.getX()) / a.getWidth());
}

float EQDisplay::dbToY (float db) const
{
    auto a = plotArea().reduced (0, 14);
    const float r = displayRange();
    return jmap (db, r, -r, a.getY(), a.getBottom());
}

float EQDisplay::yToDb (float y) const
{
    auto a = plotArea().reduced (0, 14);
    const float r = displayRange();
    return jmap (y, a.getY(), a.getBottom(), r, -r);
}

float EQDisplay::specDbToY (float db) const
{
    auto a = plotArea();
    return jmap (db, kSpecTopDb, kSpecBottomDb, a.getY(), a.getBottom());
}

//==============================================================================
RangedAudioParameter* EQDisplay::param (int band, const char* name) const
{
    return proc.apvts.getParameter (FreqFilterProcessor::pid (band, name));
}

void EQDisplay::setParam (int band, const char* name, float value)
{
    if (auto* p = param (band, name))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void EQDisplay::setSelectedBand (int b)
{
    if (b == selected) return;
    selected = b;
    if (onSelectionChanged) onSelectionChanged (b);
    repaint();
}

Point<float> EQDisplay::nodePosition (int b) const
{
    const auto bp = proc.getBandParams (b);
    const float x = freqToX ((float) bp.freq);
    const float y = ff::typeHasGain (bp.type) ? dbToY (jlimit (-displayRange(), displayRange(), (float) bp.gainDb)) : dbToY (0.0f);
    return { x, y };
}

int EQDisplay::hitTestNode (Point<float> p) const
{
    int best = -1;
    float bestD = 11.0f;
    for (int b = 0; b < ff::kNumBands; ++b)
    {
        if (! proc.isBandUsed (b)) continue;
        const float d = nodePosition (b).getDistanceFrom (p);
        if (d < bestD || (b == selected && d < 11.0f)) { bestD = d; best = b; }
    }
    return best;
}

//==============================================================================
void EQDisplay::createBandAt (Point<float> p)
{
    int b = -1;
    for (int i = 0; i < ff::kNumBands; ++i)
        if (! proc.isBandUsed (i)) { b = i; break; }
    if (b < 0) return;

    const float f = jlimit (kMinHz, 25000.0f, xToFreq (p.x));
    auto type = ff::FilterType::Bell;
    if (f < 40.0f)         type = ff::FilterType::LowCut;
    else if (f > 14000.0f) type = ff::FilterType::HighCut;

    proc.undoManager.beginNewTransaction ("Add band");
    const float scale = jmax (0.01f, proc.getGainScale());
    setParam (b, "type",   (float) (int) type);
    setParam (b, "freq",   f);
    setParam (b, "gain",   type == ff::FilterType::Bell ? jlimit (-30.0f, 30.0f, yToDb (p.y) / scale) : 0.0f);
    setParam (b, "q",      type == ff::FilterType::Bell ? 1.0f : 0.7071f);
    setParam (b, "slope",  1.0f);
    setParam (b, "stereo", 0.0f);
    setParam (b, "bypass", 0.0f);
    setParam (b, "used",   1.0f);
    selected = -1;
    setSelectedBand (b);
}

void EQDisplay::showBandMenu (int b)
{
    const auto bp = proc.getBandParams (b);
    PopupMenu types, slopes, stereo, m;
    for (int i = 0; i < 8; ++i) types.addItem (100 + i, ff::kTypeNames[i], true, (int) bp.type == i);
    for (int i = 0; i < 8; ++i) slopes.addItem (200 + i, ff::kSlopeNames[i], true, bp.slopeIndex == i);
    const int st = (int) param (b, "stereo")->convertFrom0to1 (param (b, "stereo")->getValue());
    for (int i = 0; i < 5; ++i) stereo.addItem (300 + i, ff::kStereoNames[i], true, st == i);

    m.addSectionHeader ("Band " + String (b + 1));
    m.addSubMenu ("Shape", types);
    m.addSubMenu ("Slope", slopes, ff::typeHasSlope (bp.type));
    m.addSubMenu ("Stereo Placement", stereo);
    m.addSeparator();
    m.addItem (1, "Bypass", true, proc.isBandBypassed (b));
    m.addItem (2, "Delete band");

    SafePointer<EQDisplay> safe (this);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, b] (int r)
    {
        if (safe == nullptr || r == 0) return;
        safe->proc.undoManager.beginNewTransaction();
        if (r >= 300)      safe->setParam (b, "stereo", (float) (r - 300));
        else if (r >= 200) safe->setParam (b, "slope", (float) (r - 200));
        else if (r >= 100) safe->setParam (b, "type", (float) (r - 100));
        else if (r == 1)   safe->setParam (b, "bypass", safe->proc.isBandBypassed (b) ? 0.0f : 1.0f);
        else if (r == 2)
        {
            safe->setParam (b, "used", 0.0f);
            safe->setSelectedBand (-1);
        }
        safe->repaint();
    });
}

//==============================================================================
void EQDisplay::mouseMove (const MouseEvent& e)
{
    const int h = hitTestNode (e.position);
    if (h != hovered) { hovered = h; repaint(); }
    setMouseCursor (h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void EQDisplay::mouseExit (const MouseEvent&)
{
    hovered = -1;
    repaint();
}

void EQDisplay::mouseDown (const MouseEvent& e)
{
    const int b = hitTestNode (e.position);
    if (b < 0)
    {
        if (! e.mods.isPopupMenu()) setSelectedBand (-1);
        return;
    }

    setSelectedBand (b);

    if (e.mods.isPopupMenu()) { showBandMenu (b); return; }

    if (e.mods.isAltDown())   // Alt + clic: borrar banda
    {
        proc.undoManager.beginNewTransaction ("Delete band");
        setParam (b, "used", 0.0f);
        setSelectedBand (-1);
        return;
    }

    proc.undoManager.beginNewTransaction ("Move band");
    dragging  = b;
    const auto bp = proc.getBandParams (b);
    draggingQ = ! ff::typeHasGain (bp.type);
    dragStart = e.position;
    startFreqX = freqToX ((float) bp.freq);
    startY     = nodePosition (b).y;
    startQ     = (float) bp.q;

    param (b, "freq")->beginChangeGesture();
    param (b, draggingQ ? "q" : "gain")->beginChangeGesture();
}

void EQDisplay::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;

    const float k = e.mods.isShiftDown() ? 0.15f : 1.0f;   // Shift: ajuste fino
    const auto delta = (e.position - dragStart) * k;
    const auto a = plotArea();

    if (! e.mods.isCommandDown() || draggingQ)  // Ctrl/Cmd: bloquear frecuencia
        setParam (dragging, "freq", jlimit (kMinHz, 25000.0f, xToFreq (jlimit (a.getX(), a.getRight(), startFreqX + delta.x))));

    if (draggingQ)
        setParam (dragging, "q", jlimit (0.025f, 40.0f, startQ * std::pow (2.0f, -delta.y / 35.0f)));
    else
    {
        const float scale = jmax (0.01f, proc.getGainScale());
        setParam (dragging, "gain", jlimit (-30.0f, 30.0f, yToDb (startY + delta.y) / scale));
    }
    repaint();
}

void EQDisplay::mouseUp (const MouseEvent&)
{
    if (dragging >= 0)
    {
        param (dragging, "freq")->endChangeGesture();
        param (dragging, draggingQ ? "q" : "gain")->endChangeGesture();
    }
    dragging = -1;
    repaint();
}

void EQDisplay::mouseDoubleClick (const MouseEvent& e)
{
    const int b = hitTestNode (e.position);
    if (b >= 0)
    {
        // Doble clic en un nodo: activa/desactiva (bypass)
        proc.undoManager.beginNewTransaction ("Bypass band");
        setParam (b, "bypass", proc.isBandBypassed (b) ? 0.0f : 1.0f);
    }
    else if (plotArea().contains (e.position))
        createBandAt (e.position);
}

void EQDisplay::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const int b = hitTestNode (e.position);
    if (b < 0) return;
    auto* p = param (b, "q");
    const float q = p->convertFrom0to1 (p->getValue());
    p->beginChangeGesture();
    setParam (b, "q", jlimit (0.025f, 40.0f, q * std::exp (w.deltaY * (w.isReversed ? -1.2f : 1.2f))));
    p->endChangeGesture();
}

//==============================================================================
void EQDisplay::processAnalyzer (AnalyzerFifo& fifo, std::vector<float>& ring, int& ringPos, std::vector<float>& outDb)
{
    const double sr = proc.currentSampleRate.load();
    int got = fifo.pull (pullBuf.data(), (int) pullBuf.size());
    if (got == 0)   // sin audio: decae suavemente
    {
        got = jmin ((int) pullBuf.size(), (int) (sr / 30.0));
        std::fill (pullBuf.begin(), pullBuf.begin() + got, 0.0f);
    }

    for (int i = 0; i < got; ++i)
    {
        ring[(size_t) ringPos] = pullBuf[(size_t) i];
        ringPos = (ringPos + 1) % fftSize;
    }

    for (int i = 0; i < fftSize; ++i)
        fftData[(size_t) i] = ring[(size_t) ((ringPos + i) % fftSize)];
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);

    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

    const auto a = plotArea();
    const int numPts = jmax (2, (int) (a.getWidth() / 2.0f));
    if ((int) outDb.size() != numPts) outDb.assign ((size_t) numPts, -120.0f);

    const float binHz = (float) sr / fftSize;
    const float norm = 4.0f / fftSize;

    for (int i = 0; i < numPts; ++i)
    {
        const float x0 = a.getX() + a.getWidth() * i / (float) numPts;
        const float x1 = a.getX() + a.getWidth() * (i + 1) / (float) numPts;
        const float f0 = xToFreq (x0), f1 = xToFreq (x1);
        const float b0 = f0 / binHz, b1 = f1 / binHz;

        float mag = 0.0f;
        if (b1 - b0 < 1.0f)
        {
            const float bc = 0.5f * (b0 + b1);
            const int i0 = jlimit (0, fftSize / 2 - 1, (int) bc);
            const float t = bc - (float) i0;
            mag = fftData[(size_t) i0] * (1.0f - t) + fftData[(size_t) jmin (i0 + 1, fftSize / 2)] * t;
        }
        else
        {
            for (int bin = (int) b0; bin <= jmin ((int) b1, fftSize / 2); ++bin)
                mag = jmax (mag, fftData[(size_t) bin]);
        }

        const float fc = std::sqrt (f0 * f1);
        float db = Decibels::gainToDecibels (mag * norm, -140.0f) + 4.5f * std::log2 (fc / 1000.0f);  // pendiente 4.5 dB/oct
        if (fc > sr * 0.5) db = -140.0f;

        auto& o = outDb[(size_t) i];
        o += (db - o) * (db > o ? 0.55f : 0.18f);
    }
}

Path EQDisplay::makeSpectrumPath (const std::vector<float>& db, bool closed) const
{
    Path p;
    const auto a = plotArea();
    const int n = (int) db.size();
    if (n < 2) return p;

    for (int i = 0; i < n; ++i)
    {
        const float x = a.getX() + a.getWidth() * (i + 0.5f) / (float) n;
        const float y = jlimit (a.getY(), a.getBottom() + 2.0f, specDbToY (db[(size_t) i]));
        if (i == 0) { if (closed) { p.startNewSubPath (a.getX(), a.getBottom() + 2.0f); p.lineTo (x, y); } else p.startNewSubPath (x, y); }
        else p.lineTo (x, y);
    }
    if (closed)
    {
        p.lineTo (a.getRight(), a.getBottom() + 2.0f);
        p.closeSubPath();
    }
    return p;
}

void EQDisplay::timerCallback()
{
    const int mode = (int) proc.apvts.state.getProperty ("analyzer", 3);
    if (mode == 1 || mode == 3) processAnalyzer (proc.preFifo, preRing, preRingPos, preDb);
    else { float tmp[4096]; while (proc.preFifo.pull (tmp, 4096) > 0) {} }
    if (mode == 2 || mode == 3) processAnalyzer (proc.postFifo, postRing, postRingPos, postDb);
    else { float tmp[4096]; while (proc.postFifo.pull (tmp, 4096) > 0) {} }
    repaint();
}

//==============================================================================
void EQDisplay::paint (Graphics& g)
{
    const auto full = getLocalBounds().toFloat();
    const auto a = plotArea();
    const float range = displayRange();
    const double sr = proc.currentSampleRate.load();

    g.setGradientFill (ColourGradient (ffui::bgTop, 0, 0, ffui::bgBottom, 0, full.getBottom(), false));
    g.fillAll();

    // --- Rejilla de frecuencias
    const float majors[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    for (float f = 10; f <= 30000; )
    {
        const float x = freqToX (f);
        const bool major = std::find (std::begin (majors), std::end (majors), f) != std::end (majors);
        g.setColour (ffui::grid.withAlpha (major ? 0.9f : 0.45f));
        g.drawVerticalLine (roundToInt (x), a.getY(), a.getBottom());
        const float step = f < 100 ? 10 : f < 1000 ? 100 : f < 10000 ? 1000 : 10000;
        f += step;
    }

    g.setFont (FontOptions (11.0f));
    for (auto f : majors)
    {
        const float x = freqToX (f);
        g.setColour (ffui::gridText);
        g.drawText (f >= 1000 ? String ((int) (f / 1000)) + "k" : String ((int) f),
                    Rectangle<float> (x - 20, a.getBottom() + 2, 40, kBottomLabelH - 3), Justification::centred);
    }

    // --- Rejilla de dB (EQ)
    const float step = range <= 3 ? 1.0f : range <= 6 ? 2.0f : range <= 12 ? 3.0f : 6.0f;
    for (float db = -range; db <= range + 0.01f; db += step)
    {
        const float y = dbToY (db);
        g.setColour (std::abs (db) < 0.01f ? ffui::grid.brighter (0.35f) : ffui::grid.withAlpha (0.7f));
        g.drawHorizontalLine (roundToInt (y), a.getX(), a.getRight());
        g.setColour (ffui::gold.withAlpha (0.85f));
        g.drawText ((db > 0 ? "+" : "") + String ((int) db), Rectangle<float> (a.getRight() - 30, y - 7, 26, 14), Justification::centredRight);
    }

    // Escala del analizador
    g.setColour (ffui::gridText.withAlpha (0.8f));
    g.setFont (FontOptions (10.0f));
    for (int db = -10; db >= -90; db -= 10)
    {
        const float y = specDbToY ((float) db);
        g.drawText (String (db), Rectangle<float> (a.getRight() + 2, y - 6, kRightLabelW - 4, 12), Justification::centredRight);
    }

    // --- Espectro
    {
        Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (a.toNearestInt());
        const int mode = (int) proc.apvts.state.getProperty ("analyzer", 3);
        if ((mode == 1 || mode == 3) && ! preDb.empty())
        {
            g.setColour (ffui::preSpec.withAlpha (0.13f));
            g.fillPath (makeSpectrumPath (preDb, true));
            g.setColour (ffui::preSpec.withAlpha (0.45f));
            g.strokePath (makeSpectrumPath (preDb, false), PathStrokeType (1.0f));
        }
        if ((mode == 2 || mode == 3) && ! postDb.empty())
        {
            g.setGradientFill (ColourGradient (ffui::postSpec.withAlpha (0.24f), 0, a.getY(), Colour (0xff3a1a26).withAlpha (0.35f), 0, a.getBottom(), false));
            g.fillPath (makeSpectrumPath (postDb, true));
            g.setColour (ffui::postSpec.withAlpha (0.85f));
            g.strokePath (makeSpectrumPath (postDb, false), PathStrokeType (1.2f));
        }
    }

    // --- Curvas de EQ
    const int numPts = jmax (2, (int) a.getWidth() / 2);
    std::vector<float> total ((size_t) numPts, 0.0f), xs ((size_t) numPts), freqs ((size_t) numPts);
    for (int i = 0; i < numPts; ++i)
    {
        xs[(size_t) i] = a.getX() + a.getWidth() * i / (float) (numPts - 1);
        freqs[(size_t) i] = jmin (xToFreq (xs[(size_t) i]), (float) (sr * 0.4999));
    }

    const float yTop = a.getY() - 2, yBot = a.getBottom() + 2;
    auto clampY = [&] (float y) { return jlimit (yTop, yBot, y); };
    const float zeroY = dbToY (0.0f);

    Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (a.toNearestInt());

    for (int b = 0; b < ff::kNumBands; ++b)
    {
        if (! proc.isBandUsed (b)) continue;
        const auto cascade = ff::design (proc.getBandParams (b), sr);
        const bool byp = proc.isBandBypassed (b);

        Path curve, fill;
        for (int i = 0; i < numPts; ++i)
        {
            const float db = (float) Decibels::gainToDecibels (cascade.magnitude (freqs[(size_t) i], sr), -200.0);
            if (! byp) total[(size_t) i] += db;
            const float y = clampY (dbToY (db));
            if (i == 0) { curve.startNewSubPath (xs[0], y); fill.startNewSubPath (xs[0], zeroY); fill.lineTo (xs[0], y); }
            else { curve.lineTo (xs[(size_t) i], y); fill.lineTo (xs[(size_t) i], y); }
        }
        fill.lineTo (xs.back(), zeroY);
        fill.closeSubPath();

        const auto col = ffui::bandColour (b);
        if (b == selected || b == hovered)
        {
            g.setColour (col.withAlpha (b == selected ? 0.22f : 0.12f));
            g.fillPath (fill);
        }
        g.setColour (col.withAlpha (byp ? 0.2f : (b == selected ? 0.9f : 0.4f)));
        g.strokePath (curve, PathStrokeType (b == selected ? 1.6f : 1.0f));
    }

    // Curva total
    Path sum, sumFill;
    for (int i = 0; i < numPts; ++i)
    {
        const float y = clampY (dbToY (total[(size_t) i]));
        if (i == 0) { sum.startNewSubPath (xs[0], y); sumFill.startNewSubPath (xs[0], zeroY); sumFill.lineTo (xs[0], y); }
        else { sum.lineTo (xs[(size_t) i], y); sumFill.lineTo (xs[(size_t) i], y); }
    }
    sumFill.lineTo (xs.back(), zeroY);
    sumFill.closeSubPath();
    g.setColour (ffui::gold.withAlpha (0.10f));
    g.fillPath (sumFill);
    g.setColour (ffui::gold);
    g.strokePath (sum, PathStrokeType (2.4f, PathStrokeType::curved, PathStrokeType::rounded));

    // --- Nodos
    for (int b = 0; b < ff::kNumBands; ++b)
    {
        if (! proc.isBandUsed (b)) continue;
        const auto p = nodePosition (b);
        const auto col = ffui::bandColour (b);
        const bool byp = proc.isBandBypassed (b);

        if (b == hovered || b == selected)
        {
            g.setColour (col.withAlpha (0.25f));
            g.fillEllipse (p.x - 11, p.y - 11, 22, 22);
        }
        if (byp)
        {
            g.setColour (col.withAlpha (0.6f));
            g.drawEllipse (p.x - 6, p.y - 6, 12, 12, 1.5f);
        }
        else
        {
            g.setColour (col);
            g.fillEllipse (p.x - 6, p.y - 6, 12, 12);
        }
        g.setColour (b == selected ? Colours::white : Colours::black.withAlpha (0.5f));
        g.drawEllipse (p.x - 6.5f, p.y - 6.5f, 13, 13, b == selected ? 1.6f : 1.0f);
    }

    // --- Lectura al arrastrar / pasar el ratón
    const int info = dragging >= 0 ? dragging : hovered;
    if (info >= 0)
    {
        const auto bp = proc.getBandParams (info);
        String t = freqText ((float) bp.freq);
        if (ff::typeHasGain (bp.type)) t << "   " << (bp.gainDb >= 0 ? "+" : "") << String (bp.gainDb, 2) << " dB";
        t << "   Q " << String (bp.q, 2);

        const auto p = nodePosition (info);
        g.setFont (FontOptions (12.0f));
        const float w = (float) GlyphArrangement::getStringWidthInt (g.getCurrentFont(), t) + 16.0f;
        auto box = Rectangle<float> (p.x - w * 0.5f, p.y - 38, w, 20).constrainedWithin (a.reduced (4));
        g.setColour (Colour (0xe0141a25));
        g.fillRoundedRectangle (box, 4);
        g.setColour (ffui::bandColour (info).withAlpha (0.8f));
        g.drawRoundedRectangle (box, 4, 1);
        g.setColour (ffui::text);
        g.drawText (t, box, Justification::centred);
    }
}
