// Click test: a low, HF-free input (sines) runs while presets / single controls change.
// Any burst of energy above 13 kHz right after a change is a click. Prints the worst cases.
#include "../Source/DSP/KS282FactoryPresets.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>
using namespace ks282;
static const double SR = 48000;
struct HP { double z1=0,z2=0,x1=0,x2=0,b0,b1,b2,a1,a2; HP(double f){ double w=2*M_PI*f/SR,c=std::cos(w),s=std::sin(w),al=s/(2*0.707); double a0=1+al; b0=(1+c)/2/a0; b1=-(1+c)/a0; b2=b0; a1=-2*c/a0; a2=(1-al)/a0;} double p(double x){ double y=b0*x+b1*x1+b2*x2-a1*z1-a2*z2; x2=x1;x1=x;z2=z1;z1=y; return y;} };
int main (int argc, char** argv)
{
    const int N = kNumFactoryPresets; const double hold = 0.35; const int B = 256;
    static Engine e; Params p = kFactoryPresets[0].p; e.setParams (p); e.prepare (SR); e.setParams (p);
    double ph = 0; HP h1 (13000), h2 (13000), h3 (13000), h4 (13000);
    std::vector<std::pair<double, std::string>> worst;
    auto run = [&] (double sec, double& peakHF, double& baseHF)
    {
        int n = (int) (sec * SR); std::vector<float> L (B), R (B), oL (B), oR (B);
        peakHF = 0; baseHF = 0; int i = 0;
        while (i < n)
        {
            const int len = std::min (B, n - i);
            for (int k = 0; k < len; ++k) { const double s = 0.25 * std::sin (ph) + 0.15 * std::sin (1.5 * ph); ph += 2 * M_PI * 196.0 / SR; L[k] = R[k] = (float) s; }
            e.process (L.data(), R.data(), oL.data(), oR.data(), len);
            for (int k = 0; k < len; ++k)
            {
                const double y = std::abs (h2.p (h1.p (oL[k]))) + std::abs (h4.p (h3.p (oR[k])));
                if (i + k < (int) (0.06 * SR)) peakHF = std::max (peakHF, y); else baseHF = std::max (baseHF, y);
            }
            i += len;
        }
    };
    double pk, base;
    run (1.0, pk, base);
    std::string mode = argc > 1 ? argv[1] : "presets";
    auto check = [&] (const std::string& what) { run (hold, pk, base); worst.push_back ({ 20 * std::log10 ((pk + 1e-9) / (base + 1e-5)), what + "  (" + std::to_string ((int) std::lround (20 * std::log10 (pk + 1e-12))) + " dBFS)" }); };
    if (mode == "presets")
        for (int k = 0; k < N; ++k)
        {
            const int idx = (k * 151) % N; p = kFactoryPresets[idx].p; e.setParams (p);
            if (argc > 2 && std::string (argv[2]) == kFactoryPresets[idx].name)
            {   // envelope of the HF burst, per ms, plus which params differ
                std::vector<float> L (48), R (48), oL (48), oR (48);
                for (int ms = 0; ms < 60; ++ms)
                {
                    for (int q = 0; q < 48; ++q) { const double s = 0.25 * std::sin (ph) + 0.15 * std::sin (1.5 * ph); ph += 2 * M_PI * 196.0 / SR; L[q] = R[q] = (float) s; }
                    e.process (L.data(), R.data(), oL.data(), oR.data(), 48);
                    double m = 0, a = 0; for (int q = 0; q < 48; ++q) { m = std::max (m, std::abs (h2.p (h1.p (oL[q])))); a = std::max (a, (double) std::abs (oL[q])); }
                    std::printf ("%2d ms  HF %6.1f dB  level %6.1f dB\n", ms, 20 * std::log10 (m + 1e-12), 20 * std::log10 (a + 1e-12));
                }
                return 0;
            }
            check (std::string ("preset ") + kFactoryPresets[idx].name);
        }
    else if (mode == "diag")
    {
        int a = -1, b = -1; for (int k = 0; k < N; ++k) if (std::string (kFactoryPresets[k].name) == argv[2]) b = k;
        for (int k = 0; k < N; ++k) if ((k * 151) % N == b) a = ((k - 1) * 151 % N + N) % N;
        const Params A = kFactoryPresets[a].p, Bp = kFactoryPresets[b].p;
        std::printf ("from %s to %s\n", kFactoryPresets[a].name, kFactoryPresets[b].name);
        #define F(field) { p = A; e.setParams (p); run (1.5, pk, base); Params q = A; q.field = Bp.field; e.setParams (q); check (#field); }
        F(inputLevel) F(lfEqDb) F(hfEqDb) F(directDial) F(feedback) F(mixed) F(reverb) F(longProg) F(audition) F(echoKnob) F(outputDb) F(modOff) F(modernClock) F(x10) F(audition2)
        { p = A; e.setParams (p); run (1.5, pk, base); q_all: e.setParams (Bp); check ("all"); }
    }
    else
    {
        p = kFactoryPresets[0].p; e.setParams (p); run (2.0, pk, base);
        for (int r = 0; r < 3; ++r)
        {
            p.power = false; e.setParams (p); check ("power off"); p.power = true; e.setParams (p); check ("power on"); run (1, pk, base);
            p.modOff = ! p.modOff; e.setParams (p); check ("j1"); run (1, pk, base);
            p.modernClock = ! p.modernClock; e.setParams (p); check ("clock"); run (1, pk, base);
            p.reverb = ! p.reverb; e.setParams (p); check ("echomode"); run (1, pk, base);
            p.longProg = ! p.longProg; e.setParams (p); check ("long/medium"); run (1, pk, base);
            p.audition = (p.audition + 5) % 16; p.audition2 = -1; e.setParams (p); check ("program"); run (1, pk, base);
            p.lfEqDb = p.lfEqDb < -5 ? 6.0f : -15.0f; e.setParams (p); check ("lf jump"); run (1, pk, base);
            p.hfEqDb = p.hfEqDb < -5 ? 6.0f : -15.0f; e.setParams (p); check ("hf jump"); run (1, pk, base);
            p.mixed = ! p.mixed; e.setParams (p); check ("mixed/dry"); run (1, pk, base);
            p.x10 = ! p.x10; e.setParams (p); check ("x10"); run (1, pk, base);
            p.echoKnob = (p.echoKnob + 97) % 255; e.setParams (p); e.pushToSet(); check ("push"); run (1, pk, base);
        }
    }
    std::sort (worst.rbegin(), worst.rend());
    int bad = 0; for (auto& w : worst) if (w.first > 6) ++bad;
    std::printf ("changes %zu, HF burst > 6 dB over steady state: %d\n", worst.size(), bad);
    for (int k = 0; k < std::min<int> (argc > 3 ? 100000 : 15, (int) worst.size()); ++k) std::printf ("%7.1f dB  %s\n", worst[k].first, worst[k].second.c_str());
}
