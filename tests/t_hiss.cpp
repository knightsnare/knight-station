#include "../Source/DSP/KS282FactoryPresets.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <string>
using namespace ks282;
int main()
{
    for (const char* n : { "Space Station Hall", "Endless Hall", "Cathedral", "Concert Hall", "Clean Echo 255", "Big Room" })
    {
        int idx = 0; for (int k = 0; k < kNumFactoryPresets; ++k) if (std::string (kFactoryPresets[k].name) == n) idx = k;
        static Engine e; Params p = kFactoryPresets[idx].p; e.setParams (p); e.prepare (48000); e.setParams (p);
        std::vector<float> z (256, 0.0f), L (256), R (256); double s = 0; long cnt = 0;
        for (int i = 0; i < 48000 * 6; i += 256) { e.process (z.data(), z.data(), L.data(), R.data(), 256); if (i > 48000 * 3) for (int k = 0; k < 256; ++k) { s += L[k] * L[k]; ++cnt; } }
        std::printf ("%-20s idle hiss %6.1f dBFS rms\n", n, 10 * std::log10 (s / cnt + 1e-20));
    }
}
