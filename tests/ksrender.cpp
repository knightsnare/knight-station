// Offline renderer for the Knight Station engine (test harness).
// usage: ksrender in.f32 out.f32 sr channels key=value ...
//   keys: in lf hf direct t1 t2 t3 t4 fb mixed reverb long prog echo power
//         push_at=<sample> echo2=<ms>  (turn knob to echo2 and press PUSH TO SET at sample)
//         prog2=<n> prog_at=<sample>    (switch audition program at sample)
//         block=<n>  meter=1 (print peak dB every 0.1 s)  bench=1
#include "../Source/DSP/KS282FactoryPresets.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <chrono>
using namespace ks282;
int main (int argc, char** argv)
{
    if (argc < 5) { std::fprintf (stderr, "usage\n"); return 1; }
    const double sr = std::atof (argv[3]); const int ch = std::atoi (argv[4]);
    Params p; int block = 256, clkAt = -1, clk2 = 0, knobAt = -1, knob2 = 0, pushAt = -1, echo2 = 0, prog2 = -1, progAt = -1; bool meter = false, bench = false;
    for (int i = 5; i < argc; ++i)
    {
        std::string a = argv[i]; auto e = a.find ('='); std::string k = a.substr (0, e); double v = std::atof (a.c_str() + e + 1);
        if (k == "in") p.inputLevel = (float) v; else if (k == "lf") p.lfEqDb = (float) v; else if (k == "hf") p.hfEqDb = (float) v; else if (k == "clock") p.modernClock = v != 0; else if (k == "x10") p.x10 = v != 0; else if (k == "prog2") p.audition2 = (int) v;
        else if (k == "direct") p.directDial = (float) v; else if (k == "t1") p.tapDial[0] = (float) v; else if (k == "t2") p.tapDial[1] = (float) v;
        else if (k == "t3") p.tapDial[2] = (float) v; else if (k == "t4") p.tapDial[3] = (float) v; else if (k == "fb") p.feedback = (float) v;
        else if (k == "mixed") p.mixed = v != 0; else if (k == "reverb") p.reverb = v != 0; else if (k == "long") p.longProg = v != 0;
        else if (k == "prog") p.audition = (int) v; else if (k == "echo") p.echoKnob = (int) v; else if (k == "power") p.power = v != 0;
        else if (k == "knob_at") knobAt = (int) v; else if (k == "clock_at") clkAt = (int) v; else if (k == "clock2") clk2 = (int) v; else if (k == "knob2") knob2 = (int) v;
        else if (k == "out") p.outputDb = (float) v; else if (k == "modoff") p.modOff = v != 0;
        else if (k == "preset") p = kFactoryPresets[(int) v].p;
        else if (k == "push_at") pushAt = (int) v; else if (k == "echo2") echo2 = (int) v; else if (k == "prog2") prog2 = (int) v;
        else if (k == "prog_at") progAt = (int) v; else if (k == "block") block = (int) v; else if (k == "meter") meter = v != 0; else if (k == "bench") bench = v != 0;
    }
    FILE* f = std::fopen (argv[1], "rb"); std::vector<float> in;
    { float b[4096]; size_t r; while ((r = std::fread (b, 4, 4096, f)) > 0) in.insert (in.end(), b, b + r); } std::fclose (f);
    const size_t n = in.size() / (size_t) ch;
    std::vector<float> L (n), R (n), oL (n), oR (n);
    for (size_t i = 0; i < n; ++i) { L[i] = in[i * ch]; R[i] = in[i * ch + (ch - 1)]; }
    static Engine eng; eng.setParams (p); eng.prepare (sr); eng.setParams (p);
    auto t0 = std::chrono::steady_clock::now(); size_t nextMeter = 0;
    for (size_t pos = 0; pos < n; pos += (size_t) block)
    {
        const int len = (int) std::min<size_t> ((size_t) block, n - pos);
        if (knobAt >= 0 && (int) pos >= knobAt) { p.echoKnob = knob2; eng.setParams (p); knobAt = -1; }
        if (pushAt >= 0 && (int) pos >= pushAt) { p.echoKnob = echo2; eng.setParams (p); eng.pushToSet(); pushAt = -1; }
        if (clkAt >= 0 && (int) pos >= clkAt) { p.modernClock = clk2 != 0; eng.setParams (p); clkAt = -1; }
        if (progAt >= 0 && (int) pos >= progAt) { p.audition = prog2; eng.setParams (p); progAt = -1; }
        eng.process (&L[pos], &R[pos], &oL[pos], &oR[pos], len);
        if (meter && pos >= nextMeter) { std::printf ("%.2f %.2f\n", pos / sr, eng.getPeakDb()); nextMeter += (size_t) (0.1 * sr); }
    }
    auto t1 = std::chrono::steady_clock::now();
    if (bench) std::fprintf (stderr, "realtime x%.1f\n", (n / sr) / std::chrono::duration<double> (t1 - t0).count());
    std::vector<float> out (n * 2); for (size_t i = 0; i < n; ++i) { out[2 * i] = oL[i]; out[2 * i + 1] = oR[i]; }
    FILE* g = std::fopen (argv[2], "wb"); std::fwrite (out.data(), 4, out.size(), g); std::fclose (g);
    return 0;
}
