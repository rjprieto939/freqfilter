// Herramienta de prueba offline: verifica respuesta de filtros y genera una captura de la interfaz.
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

using namespace juce;

static void setP (FreqFilterProcessor& p, const String& id, float v)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static double measureGain (FreqFilterProcessor& p, double freq, double sr, int ch = 0, bool stereoDiff = false)
{
    const int n = (int) sr;  // 1 s
    AudioBuffer<float> buf (2, 512);
    MidiBuffer midi;
    double inE = 0, outE = 0;
    int idx = 0;
    p.prepareToPlay (sr, 512);
    for (int pos = 0; pos < n; pos += 512)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float s = 0.25f * (float) std::sin (2 * MathConstants<double>::pi * freq * (idx + i) / sr);
            buf.setSample (0, i, s);
            buf.setSample (1, i, stereoDiff ? -s : s);
        }
        idx += 512;
        const bool measure = pos > n / 2;
        if (measure) for (int i = 0; i < 512; ++i) inE += buf.getSample (ch, i) * buf.getSample (ch, i);
        p.processBlock (buf, midi);
        if (measure) for (int i = 0; i < 512; ++i) outE += buf.getSample (ch, i) * buf.getSample (ch, i);
    }
    return 10.0 * std::log10 (outE / inE);
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    int failures = 0;
    auto check = [&] (const String& name, double got, double expect, double tol)
    {
        const bool ok = std::abs (got - expect) <= tol;
        if (! ok) ++failures;
        std::cout << (ok ? "[OK]   " : "[FAIL] ") << name << ": " << String (got, 2) << " dB (esperado " << String (expect, 2) << ")\n";
    };

    {
        FreqFilterProcessor p;
        const double sr = 48000;
        setP (p, "b1_used", 1); setP (p, "b1_type", 0); setP (p, "b1_freq", 1000); setP (p, "b1_gain", 6); setP (p, "b1_q", 1);
        check ("Bell +6 dB @1k", measureGain (p, 1000, sr), 6, 0.1);
        check ("Bell @100 Hz (lejos)", measureGain (p, 100, sr), 0, 0.3);

        setP (p, "b1_type", 2); setP (p, "b1_freq", 200); setP (p, "b1_slope", 3); setP (p, "b1_q", 0.7071f); // LowCut 24
        check ("LowCut 24 dB/oct @200 (-3 dB)", measureGain (p, 200, sr), -3.01, 0.15);
        check ("LowCut 24 dB/oct @100 (-24)", measureGain (p, 100, sr), -24.1, 0.6);

        setP (p, "b1_slope", 7); // 96 dB/oct
        check ("LowCut 96 dB/oct @200", measureGain (p, 200, sr), -3.01, 0.2);
        check ("LowCut 96 dB/oct @141 (-48)", measureGain (p, 141.42, sr), -48.2, 1.5);

        setP (p, "b1_slope", 2); // 18 (orden impar)
        check ("LowCut 18 dB/oct @200", measureGain (p, 200, sr), -3.01, 0.15);

        setP (p, "b1_type", 4); setP (p, "b1_freq", 5000); setP (p, "b1_slope", 1);
        check ("HighCut 12 @5k", measureGain (p, 5000, sr), -3.01, 0.15);

        setP (p, "b1_type", 1); setP (p, "b1_freq", 200); setP (p, "b1_gain", -8); setP (p, "b1_q", 0.7071f);
        check ("LowShelf -8 @30 Hz", measureGain (p, 30, sr), -8, 0.3);

        setP (p, "b1_type", 7); setP (p, "b1_freq", 1000); setP (p, "b1_gain", 6);
        check ("Tilt +6 @20 Hz", measureGain (p, 20, sr), -3, 0.3);
        check ("Tilt +6 @18 kHz", measureGain (p, 18000, sr), 3, 0.3);

        setP (p, "b1_type", 5); setP (p, "b1_freq", 1000); setP (p, "b1_q", 2);
        check ("Notch @1k (< -40 dB)", jmax (-60.0, measureGain (p, 1000, sr)), -60, 20);

        // Mid/Side: banda solo en Side, señal mono (L=R) no debe cambiar
        setP (p, "b1_type", 0); setP (p, "b1_gain", 12); setP (p, "b1_stereo", 4);
        check ("Side band, señal mono", measureGain (p, 1000, sr), 0, 0.05);
        check ("Side band, señal L=-R", measureGain (p, 1000, sr, 0, true), 12, 0.1);

        setP (p, "b1_stereo", 0); setP (p, "scale", 50);
        check ("Gain scale 50%", measureGain (p, 1000, sr), 6, 0.1);
        setP (p, "scale", 100); setP (p, "b1_bypass", 1);
        check ("Bypass de banda", measureGain (p, 1000, sr), 0, 0.01);
        setP (p, "b1_bypass", 0); setP (p, "b1_used", 0); setP (p, "output", -6);
        check ("Ganancia de salida", measureGain (p, 1000, sr), -6, 0.05);

        // Estado: guardar/restaurar
        setP (p, "b3_used", 1); setP (p, "b3_freq", 4321);
        MemoryBlock mb; p.getStateInformation (mb);
        FreqFilterProcessor p2; p2.setStateInformation (mb.getData(), (int) mb.getSize());
        check ("Estado restaurado (freq b3)", p2.apvts.getRawParameterValue ("b3_freq")->load(), 4321, 0.5);
    }

    // --- Captura de la interfaz
    if (argc > 1)
    {
        auto p = std::make_unique<FreqFilterProcessor>();
        const double sr = 48000;
        p->prepareToPlay (sr, 512);
        setP (*p, "b1_used", 1); setP (*p, "b1_type", 2); setP (*p, "b1_freq", 35); setP (*p, "b1_slope", 3); setP (*p, "b1_q", 0.7071f);
        setP (*p, "b2_used", 1); setP (*p, "b2_type", 0); setP (*p, "b2_freq", 180); setP (*p, "b2_gain", 3.5f); setP (*p, "b2_q", 0.8f);
        setP (*p, "b3_used", 1); setP (*p, "b3_type", 0); setP (*p, "b3_freq", 900); setP (*p, "b3_gain", -4); setP (*p, "b3_q", 2.5f);
        setP (*p, "b4_used", 1); setP (*p, "b4_type", 3); setP (*p, "b4_freq", 6000); setP (*p, "b4_gain", 2.5f); setP (*p, "b4_q", 0.7f);
        setP (*p, "b5_used", 1); setP (*p, "b5_type", 4); setP (*p, "b5_freq", 18000); setP (*p, "b5_slope", 1); setP (*p, "b5_q", 0.7071f);
        p->prepareToPlay (sr, 512);

        std::unique_ptr<AudioProcessorEditor> ed (p->createEditorIfNeeded());
        Random rnd (1);
        AudioBuffer<float> buf (2, 512);
        MidiBuffer midi;
        float b0 = 0, b1 = 0, b2 = 0;
        for (int k = 0; k < 40; ++k)
        {
            for (int blk = 0; blk < 4; ++blk)
            {
                for (int i = 0; i < 512; ++i)
                {   // ruido rosa + algunos tonos (tipo batería/mezcla)
                    const float w = rnd.nextFloat() * 2 - 1;
                    b0 = 0.99765f * b0 + w * 0.0990460f; b1 = 0.96300f * b1 + w * 0.2965164f; b2 = 0.57000f * b2 + w * 1.0526913f;
                    const double t = (k * 2048 + blk * 512 + i) / sr;
                    float s = 0.08f * (b0 + b1 + b2 + w * 0.1848f)
                              + 0.05f * (float) std::sin (2 * MathConstants<double>::pi * 110 * t)
                              + 0.02f * (float) std::sin (2 * MathConstants<double>::pi * 2600 * t);
                    buf.setSample (0, i, s); buf.setSample (1, i, s);
                }
                p->processBlock (buf, midi);
            }
            MessageManager::getInstance()->runDispatchLoopUntil (35);
        }
        if (auto* d = ed->findChildWithID ("x")) (void) d;
        // seleccionar banda 2 para mostrar el panel
        for (auto* c : ed->getChildren())
            if (auto* disp = dynamic_cast<EQDisplay*> (c)) disp->setSelectedBand (1);
        MessageManager::getInstance()->runDispatchLoopUntil (100);

        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        File out (argv[1]);
        out.deleteFile();
        FileOutputStream os (out);
        PNGImageFormat().writeImageToStream (img, os);
        std::cout << "Captura: " << out.getFullPathName() << "\n";
    }

    std::cout << (failures == 0 ? "TODAS LAS PRUEBAS OK\n" : "HAY FALLOS\n");
    return failures == 0 ? 0 : 1;
}
