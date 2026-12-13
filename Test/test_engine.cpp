// Offline sanity test for the DSP engine (no JUCE needed): g++ -O2 -std=c++17 Test/test_engine.cpp -o t && ./t
#include "../Source/SpaceEngine.h"
#include <cstdio>
#include <vector>

using vsp::kPi;
static const double SR = 48000.0;
static const int N = int (SR * 3), BLK = 256;

static double amp (const std::vector<float>& x, double f, int from, int len)
{
    double re = 0, im = 0;
    for (int i = 0; i < len; ++i)
    {
        const double ph = 2.0 * kPi * f * double (from + i) / SR;
        re += x[from + i] * std::cos (ph); im += x[from + i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / len;
}
static double db (double a, double b) { return 20.0 * std::log10 ((a + 1e-12) / (b + 1e-12)); }

struct Tone { double f, a; };

static void run (const char* name, const std::vector<Tone>& beat, const std::vector<Tone>& vocal,
                 vsp::SpaceEngine::Params p, bool stereoBeat = false, double rFactor = 1.0)
{
    vsp::SpaceEngine e; e.prepare (SR);
    std::vector<float> inL (N), inR (N), sc (N);
    for (int i = 0; i < N; ++i)
    {
        double l = 0; for (auto& t : beat)  l += t.a * std::sin (2 * kPi * t.f * i / SR);
        double v = 0; for (auto& t : vocal) v += t.a * std::sin (2 * kPi * t.f * i / SR);
        inL[i] = float (l); inR[i] = float (l * rFactor); sc[i] = float (v);
    }
    auto outL = inL, outR = inR;
    for (int s = 0; s + BLK <= N; s += BLK)
    {
        float* m[2] = { outL.data() + s, outR.data() + s };
        const float* sd[1] = { sc.data() + s };
        e.process (m, 2, sd, 1, BLK, p);
    }
    std::printf ("\n== %s ==\n", name);
    const int from = N - int (SR), len = int (SR);
    for (auto& t : beat)
    {
        if (!stereoBeat)
            std::printf ("  beat %6.0f Hz : %+6.2f dB\n", t.f, db (amp (outL, t.f, from, len), amp (inL, t.f, from, len)));
        else
        {   // side channel (L-R)/2 before/after
            std::vector<float> sIn (N), sOut (N);
            for (int i = 0; i < N; ++i) { sIn[i] = 0.5f * (inL[i] - inR[i]); sOut[i] = 0.5f * (outL[i] - outR[i]); }
            std::printf ("  side %6.0f Hz : %+6.2f dB\n", t.f, db (amp (sOut, t.f, from, len), amp (sIn, t.f, from, len)));
        }
    }
}

int main()
{
    const std::vector<Tone> beat  = { { 100, .1 }, { 500, .1 }, { 1000, .1 }, { 2500, .1 }, { 6000, .1 } };
    const std::vector<Tone> vocal = { { 500, .05 }, { 1000, .1 }, { 2500, .03 } };
    run ("Space=1, vocal present  (expect dips near 500/1k/2.5k, ~0 at 100 and 6k)", beat, vocal, { 1.0f, 0, false });
    run ("Space=1, vocal SILENT   (expect ~0 dB everywhere)", beat, {}, { 1.0f, 0, false });
    run ("Space=0, vocal present  (expect ~0 dB everywhere)", beat, vocal, { 0.0f, 0, false });
    run ("Bass=1                  (expect ~+5-6 dB at 50 Hz, ~0 at 1 kHz)", { { 50, .1 }, { 1000, .1 } }, {}, { 0, 1.0f, false });
    run ("Widen on, side level    (expect ~0 dB at 60 Hz, ~+4 dB at 1 kHz)", { { 60, .1 }, { 1000, .1 } }, {}, { 0, 0, true }, true, 0.5);
    return 0;
}
