// Wet-path artefact meter: a pure tone into a preset (direct off); energy between the harmonics (1-7 kHz)
// relative to the tone = everything that is not music (quantisation grain, modulation ticks, clicks).
#include "../Source/DSP/KS282FactoryPresets.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <complex>
#include <string>
using namespace ks282;
static const double SR = 48000;
static void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) { const double ang = -2 * M_PI / (double) len; std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len) { std::complex<double> w (1); for (size_t j = 0; j < len / 2; ++j) { auto u = a[i + j], v = a[i + j + len / 2] * w; a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl; } } }
}
static double measure (Params p, double inDb, double f0)
{
    static Engine e; p.directDial = 0.0f; e.setParams (p); e.prepare (SR); e.setParams (p);
    const int N = 1 << 17, warm = (int) (2.0 * SR);
    std::vector<float> L (256), R (256), oL (256), oR (256); std::vector<double> out; double ph = 0; const double a = std::pow (10.0, inDb / 20);
    for (int i = 0; i < warm + N; i += 256)
    {
        for (int k = 0; k < 256; ++k) { L[k] = R[k] = (float) (a * std::sin (ph)); ph += 2 * M_PI * f0 / SR; }
        e.process (L.data(), R.data(), oL.data(), oR.data(), 256);
        if (i >= warm) for (int k = 0; k < 256; ++k) out.push_back (oL[k]);
    }
    std::vector<std::complex<double>> X (N); for (int i = 0; i < N; ++i) X[i] = out[i] * (0.5 - 0.5 * std::cos (2 * M_PI * i / N));
    fft (X);
    double tone = 0, junk = 0;
    for (int k = 1; k < N / 2; ++k)
    {
        const double f = k * SR / N, pw = std::norm (X[k]);
        const double h = f / f0, dist = std::abs (h - std::round (h)) * f0;
        if (dist < 12.0) { if (std::round (h) == 1) tone += pw; }
        else if (f > 1000 && f < 7000) junk += pw;
    }
    (void) tone; const double ref = (double) N * N / 16.0 * std::pow (10.0, inDb / 10);   // hann-windowed sine power at the input level
    return 10 * std::log10 (junk / ref);
}
int main (int argc, char** argv)
{
    if (argc > 2)
    {
        auto find = [] (const char* n) { for (int k = 0; k < kNumFactoryPresets; ++k) if (std::string (kFactoryPresets[k].name) == n) return k; return 0; };
        const Params A = kFactoryPresets[find (argv[1])].p, B = kFactoryPresets[find (argv[2])].p;
        std::printf ("A %.1f  B %.1f\n", measure (A, -20, 261.63), measure (B, -20, 261.63));
        #define M(f) { Params q = A; q.f = B.f; std::printf ("  A with B.%-12s %6.1f\n", #f, measure (q, -20, 261.63)); }
        M(inputLevel) M(lfEqDb) M(hfEqDb) M(feedback) M(longProg) M(audition) M(echoKnob) M(modOff) M(modernClock) M(x10) M(audition2) M(reverb)
        return 0;
    }
    if (argc > 1)
    {
        int idx = 0; for (int k = 0; k < kNumFactoryPresets; ++k) if (std::string (kFactoryPresets[k].name) == argv[1]) idx = k;
        Params p = kFactoryPresets[idx].p;
        std::printf ("preset in %.1f fb %.1f prog %d long %d clock %d mod %d taps %.2f %.2f %.2f %.2f\n", p.inputLevel, p.feedback, p.audition, p.longProg, p.modernClock, p.modOff, p.tapDial[0], p.tapDial[1], p.tapDial[2], p.tapDial[3]);
        auto show = [&] (const char* what, Params q) { std::printf ("  %-26s %6.1f\n", what, measure (q, -20, 261.63)); };
        show ("as is", p);
        { Params q = p; q.modOff = true; show ("mod off", q); }
        { Params q = p; q.feedback = 0; show ("feedback 0", q); }
        { Params q = p; for (auto& t : q.tapDial) t = 0; show ("taps off", q); }
        { Params q = p; for (auto& t : q.tapDial) t = 0; q.feedback = 0; show ("taps off + fb 0 (raw path)", q); }
        { Params q = p; q.inputLevel = 3; show ("input 3", q); }
        { Params q = p; q.lfEqDb = 0; show ("lf flat", q); }
        { Params q = p; for (auto& t : q.tapDial) t = 1; show ("taps all 1", q); }
        { Params q = p; q.tapDial[3] = 1; show ("tap78 = 1", q); }
        { Params q = p; q.tapDial[0] = 1; q.tapDial[2] = 1; show ("tap12,56 = 1", q); }
        { Params q = p; q.hfEqDb = 0; show ("hf flat", q); }
        { Params q = p; q.outputDb = 0; show ("output 0", q); }
        std::printf ("  lf %.1f hf %.1f out %.1f\n", p.lfEqDb, p.hfEqDb, p.outputDb);
        { Params q = p; q.modernClock = ! q.modernClock; show ("clock toggled", q); }
        return 0;
    }
    const char* names[] = { "Space Station Hall", "Concert Hall", "Cloud Hall", "Endless Hall", "Medium Hall", "Long Echo 1.5 s" };
    for (auto* n : names)
    {
        int idx = 0; for (int k = 0; k < kNumFactoryPresets; ++k) if (std::string (kFactoryPresets[k].name) == n) idx = k;
        Params p = kFactoryPresets[idx].p;
        Params q = p; q.modOff = true;
        std::printf ("%-20s  between-harmonics junk re tone:  -6 dB in %6.1f | -20 dB in %6.1f | -40 dB in %6.1f | J1 mod off (-20) %6.1f\n", n,
                     measure (p, -6, 261.63), measure (p, -20, 261.63), measure (p, -40, 261.63), measure (q, -20, 261.63));
    }
}
