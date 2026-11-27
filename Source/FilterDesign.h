#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace ff
{
constexpr int kNumBands      = 8;
constexpr int kMaxSections   = 8;   // 96 dB/oct = orden 16 = 8 biquads
constexpr double kPi         = 3.14159265358979323846;

enum class FilterType { Bell = 0, LowShelf, LowCut, HighShelf, HighCut, Notch, BandPass, TiltShelf };
enum class StereoMode { Stereo = 0, Left, Right, Mid, Side };

inline const char* const kTypeNames[]   = { "Bell", "Low Shelf", "Low Cut", "High Shelf", "High Cut", "Notch", "Band Pass", "Tilt Shelf" };
inline const char* const kSlopeNames[]  = { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct" };
inline const int         kSlopeDb[]     = { 6, 12, 18, 24, 36, 48, 72, 96 };
inline const char* const kStereoNames[] = { "Stereo", "Left", "Right", "Mid", "Side" };

inline bool typeHasGain (FilterType t)
{
    return t == FilterType::Bell || t == FilterType::LowShelf || t == FilterType::HighShelf || t == FilterType::TiltShelf;
}

inline bool typeHasSlope (FilterType t)
{
    return t == FilterType::LowCut || t == FilterType::HighCut || t == FilterType::BandPass;
}

/** Coeficientes normalizados (a0 = 1). */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    std::complex<double> response (double w) const
    {
        const std::complex<double> z1 = std::polar (1.0, -w);
        const std::complex<double> z2 = z1 * z1;
        return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
    }
};

struct BandParams
{
    FilterType type = FilterType::Bell;
    double freq  = 1000.0;
    double gainDb = 0.0;
    double q     = 1.0;
    int slopeIndex = 1;
};

struct Cascade
{
    std::array<Biquad, kMaxSections> s;
    int num = 1;

    double magnitude (double freq, double sampleRate) const
    {
        const double w = 2.0 * kPi * freq / sampleRate;
        double m = 1.0;
        for (int i = 0; i < num; ++i)
            m *= std::abs (s[(size_t) i].response (w));
        return m;
    }
};

namespace detail
{
    inline Biquad norm (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    inline Biquad lowpass2 (double w0, double q)
    {
        const double c = std::cos (w0), al = std::sin (w0) / (2.0 * q);
        return norm ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }

    inline Biquad highpass2 (double w0, double q)
    {
        const double c = std::cos (w0), al = std::sin (w0) / (2.0 * q);
        return norm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }

    inline Biquad lowpass1 (double w0)
    {
        const double k = std::tan (w0 / 2);
        return { k / (1 + k), k / (1 + k), 0, (k - 1) / (k + 1), 0 };
    }

    inline Biquad highpass1 (double w0)
    {
        const double k = std::tan (w0 / 2);
        return { 1 / (1 + k), -1 / (1 + k), 0, (k - 1) / (k + 1), 0 };
    }

    inline Biquad peak (double w0, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), c = std::cos (w0), al = std::sin (w0) / (2.0 * q);
        return norm (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }

    inline Biquad lowShelf (double w0, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), c = std::cos (w0), al = std::sin (w0) / (2.0 * q);
        const double sa = 2 * std::sqrt (A) * al;
        return norm (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
                     (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }

    inline Biquad highShelf (double w0, double q, double gainDb)
    {
        const double A = std::pow (10.0, gainDb / 40.0), c = std::cos (w0), al = std::sin (w0) / (2.0 * q);
        const double sa = 2 * std::sqrt (A) * al;
        return norm (A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
                     (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }

    inline Biquad notch (double w0, double q)
    {
        const double c = std::cos (w0), al = std::sin (w0) / (2.0 * q);
        return norm (1, -2 * c, 1, 1 + al, -2 * c, 1 - al);
    }

    inline Biquad bandpass (double w0, double q)
    {
        const double c = std::cos (w0), al = std::sin (w0) / (2.0 * q);
        return norm (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
}

/** Diseña la cascada de biquads de una banda. Q = 0.707 es neutro en los cortes. */
inline Cascade design (const BandParams& p, double sampleRate)
{
    Cascade c;
    const double f  = std::clamp (p.freq, 10.0, sampleRate * 0.49);
    const double w0 = 2.0 * kPi * f / sampleRate;
    const double q  = std::clamp (p.q, 0.025, 40.0);

    switch (p.type)
    {
        case FilterType::Bell:      c.s[0] = detail::peak (w0, q, p.gainDb); c.num = 1; break;
        case FilterType::LowShelf:  c.s[0] = detail::lowShelf (w0, q, p.gainDb); c.num = 1; break;
        case FilterType::HighShelf: c.s[0] = detail::highShelf (w0, q, p.gainDb); c.num = 1; break;
        case FilterType::Notch:     c.s[0] = detail::notch (w0, q); c.num = 1; break;

        case FilterType::TiltShelf:
        {
            // Inclinación centrada en f: -g/2 por debajo, +g/2 por encima
            c.s[0] = detail::highShelf (w0, q, p.gainDb);
            const double k = std::pow (10.0, -p.gainDb / 40.0);
            c.s[0].b0 *= k; c.s[0].b1 *= k; c.s[0].b2 *= k;
            c.num = 1;
            break;
        }

        case FilterType::BandPass:
        {
            const int n = std::max (1, kSlopeDb[p.slopeIndex] / 12);
            for (int i = 0; i < n; ++i)
                c.s[(size_t) i] = detail::bandpass (w0, q);
            c.num = n;
            break;
        }

        case FilterType::LowCut:
        case FilterType::HighCut:
        {
            const bool hp   = p.type == FilterType::LowCut;
            const int order = kSlopeDb[p.slopeIndex] / 6;
            const int pairs = order / 2;
            const double resonance = q / 0.70710678;   // la Q escala la sección más resonante
            int n = 0;

            for (int k = 0; k < pairs; ++k)
            {
                const double theta = (order % 2 == 0) ? kPi * (2.0 * k + 1.0) / (2.0 * order)
                                                      : kPi * (k + 1.0) / order;
                double sq = 1.0 / (2.0 * std::cos (theta));
                if (k == pairs - 1) sq *= resonance;
                c.s[(size_t) n++] = hp ? detail::highpass2 (w0, sq) : detail::lowpass2 (w0, sq);
            }

            if (order % 2 == 1)
                c.s[(size_t) n++] = hp ? detail::highpass1 (w0) : detail::lowpass1 (w0);

            c.num = n;
            break;
        }
    }

    return c;
}
} // namespace ff
