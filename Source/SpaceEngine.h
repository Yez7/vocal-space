// Vocal Space - DSP engine. Pure C++ (no JUCE), zero latency, no allocations in process().
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace vsp
{
constexpr double kPi = 3.14159265358979323846;

// Transposed direct-form II biquad, RBJ cookbook coefficients, 2 channels of state.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] = { 0, 0 }, z2[2] = { 0, 0 };

    inline float process (float x, int ch) noexcept
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }

    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }

    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
    {
        b0 = float (nb0 / na0); b1 = float (nb1 / na0); b2 = float (nb2 / na0);
        a1 = float (na1 / na0); a2 = float (na2 / na0);
    }

    void setPeak (double sr, double f, double q, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }

    void setBandPass (double sr, double f, double q) noexcept
    {
        const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set (al, 0, -al, 1 + al, -2 * c, 1 - al);
    }

    void setLowPass (double sr, double f, double q) noexcept
    {
        const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void setHighPass (double sr, double f, double q) noexcept
    {
        const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }

    void setLowShelf (double sr, double f, double gainDb) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPi * f / sr, c = std::cos (w);
        const double beta = 2.0 * std::sqrt (A) * (std::sin (w) / 2.0 * std::sqrt (2.0)); // shelf slope S = 1
        set (A * ((A + 1) - (A - 1) * c + beta),
             2 * A * ((A - 1) - (A + 1) * c),
             A * ((A + 1) - (A - 1) * c - beta),
             (A + 1) + (A - 1) * c + beta,
             -2 * ((A - 1) + (A + 1) * c),
             (A + 1) + (A - 1) * c - beta);
    }
};

class SpaceEngine
{
public:
    static constexpr int kBands = 12;

    struct Params
    {
        float space = 0.0f;   // 0..1  how much room to carve for the vocal
        float bass  = 0.0f;   // 0..1  low-shelf boost on the beat
        bool  widen = false;  // widen the beat (mid/side, highs only; lows stay mono-safe)
    };

    std::array<std::atomic<float>, kBands> bandDipDb {};   // current dip per band, for the UI

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int b = 0; b < kBands; ++b)
        {
            const double t = double (b) / double (kBands - 1);
            centre[b] = kLoHz * std::pow (kHiHz / kLoHz, t);
            analysis[b].setBandPass (sr, centre[b], 2.6);
        }
        lp1.setLowPass (sr, kCrossHz, 0.70710678);  lp2 = lp1;
        hp1.setHighPass (sr, kCrossHz, 0.70710678); hp2 = hp1;
        reset();
    }

    void reset()
    {
        for (int b = 0; b < kBands; ++b)
        {
            analysis[b].reset(); dip[b].reset();
            env[b] = 0.0; gainDb[b] = 0.0f; bandDipDb[b].store (0.0f);
        }
        bassShelf.reset(); bassDb = 0.0f; width = 1.0f;
        lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset();
    }

    // main: in-place beat audio. side: vocal sidechain (may be null). n samples.
    void process (float* const* main, int nMain, const float* const* side, int nSide, int n, const Params& p)
    {
        if (n <= 0 || nMain <= 0 || sr <= 0.0) return;
        const double blockSec = double (n) / sr;
        const int chans = std::min (nMain, 2);

        // ---- 1. listen to the vocal, decide how much to dip each band ----
        float target[kBands] = {};
        const bool hasSide = (side != nullptr && nSide > 0 && side[0] != nullptr);
        if (hasSide)
        {
            double acc[kBands] = {};
            for (int i = 0; i < n; ++i)
            {
                const float x = nSide > 1 ? 0.5f * (side[0][i] + side[1][i]) : side[0][i];
                for (int b = 0; b < kBands; ++b)
                {
                    const float y = analysis[b].process (x, 0);
                    acc[b] += double (y) * double (y);
                }
            }

            const double aAtk = std::exp (-blockSec / 0.010), aRel = std::exp (-blockSec / 0.120);
            double levelDb[kBands], maxDb = -200.0, total = 0.0;
            for (int b = 0; b < kBands; ++b)
            {
                const double ms = acc[b] / double (n);
                env[b] = ms > env[b] ? ms + aAtk * (env[b] - ms) : ms + aRel * (env[b] - ms);
                total += env[b];
                levelDb[b] = 10.0 * std::log10 (env[b] + 1e-12);
                maxDb = std::max (maxDb, levelDb[b]);
            }

            // no vocal -> no dipping (fades in between -60 and -45 dBFS)
            const double presence = std::clamp ((10.0 * std::log10 (total + 1e-12) + 60.0) / 15.0, 0.0, 1.0);

            for (int b = 0; b < kBands; ++b)
            {
                // bands within 18 dB of the vocal's strongest band get dipped; strongest gets the most
                const double w = std::clamp ((levelDb[b] - maxDb + 18.0) / 18.0, 0.0, 1.0);
                target[b] = float (-double (p.space) * kMaxDipDb * std::pow (w, 2.0) * presence);
            }
        }
        else
        {
            for (int b = 0; b < kBands; ++b) env[b] = 0.0;
        }

        // ---- 2. smooth and apply the dips to the beat ----
        const float gSmooth = float (1.0 - std::exp (-blockSec / 0.030));
        bool active[kBands];
        for (int b = 0; b < kBands; ++b)
        {
            gainDb[b] += gSmooth * (target[b] - gainDb[b]);
            bandDipDb[b].store (gainDb[b]);
            active[b] = std::abs (gainDb[b]) > 0.02f;
            if (active[b]) dip[b].setPeak (sr, centre[b], kDipQ, gainDb[b]);
            else           dip[b].reset();
        }
        for (int c = 0; c < chans; ++c)
        {
            float* d = main[c];
            for (int i = 0; i < n; ++i)
            {
                float x = d[i];
                for (int b = 0; b < kBands; ++b)
                    if (active[b]) x = dip[b].process (x, c);
                d[i] = x;
            }
        }

        // ---- 3. bass boost ----
        bassDb += float (1.0 - std::exp (-blockSec / 0.020)) * (p.bass * kMaxBassDb - bassDb);
        if (std::abs (bassDb) > 0.02f)
        {
            bassShelf.setLowShelf (sr, kBassHz, bassDb);
            for (int c = 0; c < chans; ++c)
                for (int i = 0; i < n; ++i)
                    main[c][i] = bassShelf.process (main[c][i], c);
        }
        else bassShelf.reset();

        // ---- 4. widener: M/S on everything above the crossover, lows untouched ----
        const float wTarget = p.widen ? kWidenAmount : 1.0f;
        if (chans == 2 && (p.widen || width > 1.001f))
        {
            const float wCoef = float (1.0 - std::exp (-1.0 / (0.020 * sr)));
            for (int i = 0; i < n; ++i)
            {
                width += wCoef * (wTarget - width);
                const float L = main[0][i], R = main[1][i];
                const float lowL = lp2.process (lp1.process (L, 0), 0);
                const float lowR = lp2.process (lp1.process (R, 1), 1);
                const float hiL  = hp2.process (hp1.process (L, 0), 0);
                const float hiR  = hp2.process (hp1.process (R, 1), 1);
                const float m = 0.5f * (hiL + hiR);
                const float s = 0.5f * (hiL - hiR) * width;
                main[0][i] = lowL + m + s;
                main[1][i] = lowR + m - s;
            }
        }
        else
        {
            width = wTarget;
            lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset();
        }
    }

private:
    static constexpr double kLoHz = 120.0, kHiHz = 8000.0;
    static constexpr double kMaxDipDb = 5.5;
    static constexpr double kDipQ = 1.5;
    static constexpr float  kMaxBassDb = 6.0f;
    static constexpr double kBassHz = 80.0;
    static constexpr double kCrossHz = 150.0;
    static constexpr float  kWidenAmount = 1.6f;

    double sr = 0.0;
    double centre[kBands] = {};
    Biquad analysis[kBands], dip[kBands];
    double env[kBands] = {};
    float  gainDb[kBands] = {};
    Biquad bassShelf;
    float  bassDb = 0.0f;
    Biquad lp1, lp2, hp1, hp2;
    float  width = 1.0f;
};
} // namespace vsp
