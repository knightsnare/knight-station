#include "../Source/DSP/KS282FactoryPresets.h"
#include <cstdio>
#include <cmath>
#include <vector>
#include <string>
using namespace ks282;
int main (int argc, char** argv)
{
    std::vector<float> src; { FILE* f = std::fopen (argv[1], "rb"); float b[2]; while (std::fread (b, 4, 2, f) == 2) src.push_back (b[0]); std::fclose (f); }
    const float g = (float) atof (argv[2]);
    int idx = 0; for (int k = 0; k < kNumFactoryPresets; ++k) if (std::string (kFactoryPresets[k].name) == "Big Room") idx = k;
    for (float dial : { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 6.5f, 7.0f, 8.0f, 9.0f, 10.0f })
    {
        static Engine e; Params p = kFactoryPresets[idx].p; p.inputLevel = dial; p.directDial = 0; e.setParams (p); e.prepare (48000); e.setParams (p);
        std::vector<float> L (256), R (256), x (256); float pk = -120;
        for (size_t i = 0; i + 256 < src.size() && i < 48000 * 8; i += 256) { for (int k = 0; k < 256; ++k) x[k] = src[i + k] * g; e.process (x.data(), x.data(), L.data(), R.data(), 256); pk = std::max (pk, e.getPeakDb()); }
        std::printf ("input %4.1f  peak meter %6.1f dB  gain %5.1f dB\n", dial, pk, 20 * std::log10 (Engine::inputGain (dial) + 1e-9));
    }
}
