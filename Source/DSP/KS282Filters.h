// Knight Station KNS 282 — filter and resampling building blocks
// Knightsnare. All code original.
#pragma once
#include <cmath>
#include <vector>
#include <complex>
#include <algorithm>

namespace ks282
{

constexpr double kPi = 3.14159265358979323846;

// --------------------------------------------------------------------------
// Biquad (transposed direct form II, double state)
// --------------------------------------------------------------------------
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    inline double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }

    // Bilinear transform of an analogue section (b2 s^2 + b1 s + b0)/(a2 s^2 + a1 s + a0).
    // K = 2*fs, or prewarped K = w / tan(w / (2 fs)).
    void setAnalog (double ab2, double ab1, double ab0,
                    double aa2, double aa1, double aa0, double K) noexcept
    {
        const double K2 = K * K;
        const double B0 = ab2 * K2 + ab1 * K + ab0;
        const double B1 = 2.0 * (ab0 - ab2 * K2);
        const double B2 = ab2 * K2 - ab1 * K + ab0;
        const double A0 = aa2 * K2 + aa1 * K + aa0;
        const double A1 = 2.0 * (aa0 - aa2 * K2);
        const double A2 = aa2 * K2 - aa1 * K + aa0;
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
};

inline double prewarpK (double fHz, double fs) noexcept
{
    const double w = 2.0 * kPi * fHz;
    return w / std::tan (w / (2.0 * fs));
}

// Even-order Chebyshev type I low-pass (models the 7 kHz anti-alias /
// reconstruction filters). Ripple-band edge at fc. Peak passband gain = 1.
struct ChebyLP
{
    std::vector<Biquad> s;

    void design (int order, double rippleDb, double fc, double fs)
    {
        s.assign ((size_t) order / 2, Biquad{});
        const double eps = std::sqrt (std::pow (10.0, rippleDb / 10.0) - 1.0);
        const double v = std::asinh (1.0 / eps) / order;
        const double wc = 2.0 * kPi * fc;
        const double K = prewarpK (fc, fs);
        double dcGain = 1.0;
        for (int k = 0; k < order / 2; ++k)
        {
            const double th = kPi * (2.0 * k + 1.0) / (2.0 * order);
            const double re = -std::sinh (v) * std::sin (th);
            const double im =  std::cosh (v) * std::cos (th);
            const double m2 = (re * re + im * im) * wc * wc;
            s[(size_t) k].setAnalog (0, 0, m2, 1.0, -2.0 * re * wc, m2, K);
        }
        // even order: DC sits at the ripple bottom (peak 0 dB)
        dcGain = 1.0 / std::sqrt (1.0 + eps * eps);
        s[0].b0 *= dcGain; s[0].b1 *= dcGain; s[0].b2 *= dcGain;
    }
    inline double process (double x) noexcept { for (auto& q : s) x = q.process (x); return x; }
    void reset() noexcept { for (auto& q : s) q.reset(); }
};

// 7th-order elliptic low-pass, 0.3 dB ripple, 50 dB stopband (LPF-1/2/3 in the
// SST-282: "steep, about 50 dB of stopband"). Passband edge fp; -50 dB reached at
// 1.145*fp (7 kHz -> 8.0 kHz = half the 16 kHz sample rate).
struct EllipticLP
{
    static constexpr double proto[3][6] =
    {
        { 0.352469148910, 0.000000000000, 0.472756451493, 1.000000000000, 0.585596363844, 0.472756451493 },
        { 0.500539044378, 0.000000000000, 0.855634821638, 1.000000000000, 0.238463408973, 0.855634821638 },
        { 0.244529971792, 0.000000000000, 1.019542090308, 1.000000000000, 0.057537072805, 1.019542090308 }
    };
    static constexpr double realPole = 0.422915046006;
    Biquad s[3];
    double rb0 = 1, rb1 = 0, ra1 = 0, rz = 0;

    void design (double fp, double fs)
    {
        const double wc = 2.0 * kPi * fp, K = prewarpK (fp, fs);
        for (int i = 0; i < 3; ++i)
        {
            const double* q = proto[i];
            s[i].setAnalog (q[0] / (wc * wc), q[1] / wc, q[2], q[3] / (wc * wc), q[4] / wc, q[5], K);
        }
        // first-order section p/(s+p), s -> s/wc
        const double p = realPole;
        const double B0 = p, B1 = p, A0 = K / wc + p, A1 = p - K / wc;
        rb0 = B0 / A0; rb1 = B1 / A0; ra1 = A1 / A0;
    }
    inline double process (double x) noexcept
    {
        const double y = rb0 * x + rz; rz = rb1 * x - ra1 * y;
        double v = y;
        for (auto& q : s) v = q.process (v);
        return v;
    }
    void reset() noexcept { rz = 0; for (auto& q : s) q.reset(); }
};

// Simple first/second-order helpers
struct OnePole
{
    double b0 = 1, b1 = 0, a1 = 0, z = 0;
    inline double process (double x) noexcept { const double y = b0 * x + z; z = b1 * x - a1 * y; return y; }
    void reset() noexcept { z = 0; }
    void setAnalog (double nb1, double nb0, double na1, double na0, double K) noexcept
    {
        const double B0 = nb1 * K + nb0, B1 = nb0 - nb1 * K;
        const double A0 = na1 * K + na0, A1 = na0 - na1 * K;
        b0 = B0 / A0; b1 = B1 / A0; a1 = A1 / A0;
    }
};

inline void designHP2 (Biquad& b, double fc, double fs, double q = 0.7071)
{
    const double w = 2.0 * kPi * fc;
    b.setAnalog (1.0, 0.0, 0.0, 1.0, w / q, w * w, prewarpK (fc, fs));
}

inline void designHP1 (OnePole& p, double fc, double fs)
{
    const double w = 2.0 * kPi * fc;
    p.setAnalog (1.0, 0.0, 1.0, w, prewarpK (fc, fs));
}

// LF CUT: first-order low shelf, transition ~60..300 Hz (panel graphic),
// DC gain = cut. Centre 134 Hz.
inline void designLowShelfCut (OnePole& p, double cutDb, double fs)
{
    const double g = std::pow (10.0, -std::max (0.0, cutDb) / 20.0);
    const double fc = 134.0;
    const double wc = 2.0 * kPi * fc;
    const double wz = wc * std::sqrt (g), wp = wc / std::sqrt (g);
    // H(s) = (s + wz) / (s + wp)
    p.setAnalog (1.0, wz, 1.0, wp, prewarpK (fc, fs));
}

// HF CUT: first-order high shelf, transition ~2..7 kHz (panel graphic),
// HF gain = cut. Centre 3.74 kHz.
inline void designHighShelfCut (OnePole& p, double cutDb, double fs)
{
    const double g = std::pow (10.0, -std::max (0.0, cutDb) / 20.0);
    const double fc = 3742.0;
    const double wc = 2.0 * kPi * fc;
    const double wp = wc * std::sqrt (g), wz = wc / std::sqrt (g);
    // H(s) = (s/wz + 1) / (s/wp + 1)
    p.setAnalog (1.0 / wz, 1.0, 1.0 / wp, 1.0, prewarpK (fc, fs));
}

// --------------------------------------------------------------------------
// Kaiser-windowed sinc table for band-limited interpolation
// --------------------------------------------------------------------------
struct SincTable
{
    static constexpr int kHalf = 16;            // taps each side
    static constexpr int kTaps = 2 * kHalf;
    static constexpr int kPhases = 1024;
    std::vector<float> t;                       // (kPhases+1) * kTaps

    static double besselI0 (double x)
    {
        double s = 1.0, d = 1.0;
        for (int k = 1; k < 40; ++k) { d *= (x / (2.0 * k)) * (x / (2.0 * k)); s += d; }
        return s;
    }

    void build (double bandwidth, double beta = 9.0)
    {
        t.assign ((size_t) (kPhases + 1) * kTaps, 0.0f);
        const double i0b = besselI0 (beta);
        for (int p = 0; p <= kPhases; ++p)
        {
            const double frac = (double) p / kPhases;
            double sum = 0.0;
            std::vector<double> row (kTaps);
            for (int j = 0; j < kTaps; ++j)
            {
                // tap j sits at offset (j - kHalf + 1) from floor(t); distance u = offset - frac
                const double u = (double) (j - kHalf + 1) - frac;
                const double x = u * bandwidth;
                const double sinc = std::abs (x) < 1e-12 ? 1.0 : std::sin (kPi * x) / (kPi * x);
                const double r = u / (double) kHalf;
                const double w = std::abs (r) >= 1.0 ? 0.0 : besselI0 (beta * std::sqrt (1.0 - r * r)) / i0b;
                row[(size_t) j] = sinc * w;
                sum += row[(size_t) j];
            }
            for (int j = 0; j < kTaps; ++j)
                t[(size_t) p * kTaps + (size_t) j] = (float) (row[(size_t) j] / sum); // unity DC
        }
    }

    // hist: ring with mask, newestIndex = index of sample floor(t)+kHalf
    inline float interp (const float* ring, int mask, int baseIndex, double frac) const noexcept
    {
        const double pf = frac * kPhases;
        int p = (int) pf; const float a = (float) (pf - p);
        if (p >= kPhases) { p = kPhases - 1; }
        const float* r0 = &t[(size_t) p * kTaps];
        const float* r1 = r0 + kTaps;
        float acc = 0.0f;
        int idx = baseIndex - kHalf + 1;
        for (int j = 0; j < kTaps; ++j)
        {
            const float k = r0[j] + a * (r1[j] - r0[j]);
            acc += k * ring[(idx + j) & mask];
        }
        return acc;
    }
};

} // namespace ks282
