// Knight Station KNS 282 — sound engine (v3: component-level analogue model)
// Knightsnare. All code original. Modelled on the SST-282 service manual (timing,
// converter, board schematics ANA-1 / ADA-1 / ADS-1 / MOM-1), US patent 4,268,717,
// the owner's manual spec sheet, and measurements of hardware recordings.
//
// Signal flow (ANA-1):
//   IN -> U2 (x4.05, INPUT LEVEL pot loaded by 37k) -+-> DIRECT pot -> U10/U11 (out) ------------+
//                                                    |                                           |
//                Sallen-Key pre-emphasis (U12) -> summer U12 (-1) <- RV9A x3.79 <- 4k LP <- shelf <- R1-15 (sum of 15 taps, -1/15.6)
//                                                    |              <- RV9B x0.88 <- ECHO tap
//                                         LPF-1 (7th-order elliptic) -> U2 (-1) -> LF EQ -> HF EQ -> ADC (11-bit, 16 kHz)
//                                                    |
//                         4096-word memory -> 8 audition taps -> pots (47k load) -> U9 (-8.2/47) -> LPF-2/3 -> U10/U11 (-24/8.2)
#pragma once
#include "KS282Filters.h"
#include "KS282Programs.h"
#include "KS282Circuit.h"
#include <atomic>
#include <cstdint>
#include <cstring>

namespace ks282
{

constexpr double kFs16    = 16000.0;    // 8.192 MHz / 2 / 256 bit-times (service manual)
constexpr int    kMemSize = 4096;       // memory words (256 ms) at the 1978 clock
constexpr int    kMemMax  = 131072;     // MODERN CLOCK and DELAY 10x: room for 2550 ms at 32 kHz
constexpr int    kUnit    = 16;         // samples per millisecond at the 1978 clock

// Panel values (the plugin maps its knobs to these).
struct Params
{
    float inputLevel = 5.0f;          // dial 0..10 (5 = unity in the plugin's level reference)
    float lfEqDb     = 0.0f;          // -15 (cut) .. 0 (flat) .. +6 (boost); the 1978 panel was cut only, 0..10 dB
    float hfEqDb     = 0.0f;          // same, measured at 7 kHz
    float directDial = 1.0f;          // pot rotation 0..1 (∞ .. 0 dB)
    float tapDial[4] = { 1, 1, 1, 1 };// TAPS 1&2, 3&4, 5&6, 7&8, rotation 0..1
    float feedback   = 0.0f;          // dial 0..10
    bool  mixed      = true;          // MIXED (true) / DRY
    bool  reverb     = true;          // REVERB (true) / ECHO
    bool  longProg   = true;          // REVERB PROGRAM: LONG (true) / MEDIUM
    int   audition   = 0;             // 0..15 (upper row 0-7, lower row 8-15)
    int   echoKnob   = 120;           // ECHO DELAY TIME knob, 0..255 ms
    bool  power      = true;
    // ---- preset-bar extras (not on the 1978 panel) ----
    float outputDb   = 0.0f;          // output trim, -24..+12 dB
    bool  modOff     = false;         // service jumper J1: modulation counter forced to zero
    bool  modernClock = false;        // MODERN CLOCK: 32 kHz clock, 8192 words, clock-tied filters scaled x2
    bool  x10        = false;         // DELAY 10x: echo delay time x10 (to 2550 ms); ECHO / REPEAT taps follow it
    int   audition2  = -1;            // second program pressed in the same row, or -1
};

// A linear 50k pot used as a divider whose wiper drives a load resistor (virtual ground).
inline double loadedPot (double x, double rLoad) noexcept
{
    x = std::clamp (x, 0.0, 1.0);
    if (x <= 0.0) return 0.0;
    const double rb = x * circuit::kPot, rt = (1.0 - x) * circuit::kPot;
    const double rp = rb * rLoad / (rb + rLoad);
    return rp / (rt + rp);
}

// Panel mixer pots (TAPS): ∞ .. 0 dB. The printed 18/12/9/6/3 dB marks are this law.
inline float mixerGain (float dial) noexcept  { return (float) loadedPot (dial, circuit::kLoadTap); }
inline float directGain (float dial) noexcept { return (float) loadedPot (dial, circuit::kLoadDirect); }

// Generic second-order-section cascade (rows b0 b1 b2 a0 a1 a2)
template <size_t N>
struct SosCascade
{
    double c[N][5] {};   // b0 b1 b2 a1 a2 (normalised)
    double z[N][2] {};
    void set (const double (&rows)[N][6])
    {
        for (size_t i = 0; i < N; ++i)
        {
            const double a0 = rows[i][3];
            c[i][0] = rows[i][0] / a0; c[i][1] = rows[i][1] / a0; c[i][2] = rows[i][2] / a0;
            c[i][3] = rows[i][4] / a0; c[i][4] = rows[i][5] / a0;
        }
        reset();
    }
    void reset() { std::memset (z, 0, sizeof (z)); }
    inline double process (double x) noexcept
    {
        for (size_t i = 0; i < N; ++i)
        {
            const double y = c[i][0] * x + z[i][0];
            z[i][0] = c[i][1] * x - c[i][3] * y + z[i][1];
            z[i][1] = c[i][2] * x - c[i][4] * y;
            x = y;
        }
        return x;
    }
};

// LPF-1/2/3 from the schematic, bilinear at any rate
struct CircuitLPF
{
    Biquad s[3]; OnePole r;
    // scale = 1: the 1978 filter (7.4 kHz). scale = 2: MODERN CLOCK (every capacitor halved, 14.8 kHz).
    void design (double fs, double scale = 1.0)
    {
        scale = std::min (scale, 0.45 * fs / 7400.0);   // never past the host Nyquist
        const double K = prewarpK (7400.0 * scale, fs), a = scale, a2 = scale * scale;
        for (int i = 0; i < 3; ++i)
        {
            const double* q = circuit::kLpfSections[i];
            s[i].setAnalog (q[0] / a2, q[1] / a, q[2], q[3] / a2, q[4] / a, q[5], K);
        }
        const double p = circuit::kLpfRealPole * scale;
        r.setAnalog (0.0, p, 1.0, p, K);
    }
    inline double process (double x) noexcept { x = r.process (x); for (auto& q : s) x = q.process (x); return x; }
    void reset() noexcept { r.reset(); for (auto& q : s) q.reset(); }
};

// EQUALIZATION. Cut side = the ANA-1 networks: LF CUT (C6 0.047u across RV2, R8 24k) and
// HF CUT (RV3 -> R9 100, R10 100 + C7 to ground). The 1978 pots (50k) give up to ~10 dB; the Knight
// Station panel uses 120k / 100k pots for up to 15 dB. Boost side (new): the same network moved into
// the op-amp feedback path, i.e. the exact reciprocal shape (LF), and a bounded first-order shelf (HF),
// so boosts are as clean as the cuts. Boosts shape what goes in; the recirculating loop keeps the
// cut-only network, so feedback stays as stable as the original.
struct CircuitEQ
{
    OnePole lf, hf;
    static constexpr double kRv2Max = 120e3, kRv3Max = 100e3;
    static double rv2ForDb (double db) { return std::clamp (circuit::kR8 * (std::pow (10.0, std::max (0.0, db) / 20.0) - 1.0), 0.0, kRv2Max); }
    static double hfMag (double rv3, double f)
    {
        const double w = 2.0 * kPi * f, C = circuit::kC7;
        const double nr = w * circuit::kR10 * C, dr = w * (rv3 + circuit::kR9 + circuit::kR10) * C;
        return std::sqrt ((1.0 + nr * nr) / (1.0 + dr * dr));
    }
    static double rv3ForDb (double db)
    {
        if (db <= 0.0) return 0.0;
        const double target = std::pow (10.0, -db / 20.0);
        double lo = 0.0, hi = kRv3Max;
        if (hfMag (hi, 7000.0) > target) return hi;
        for (int i = 0; i < 60; ++i) { const double m = 0.5 * (lo + hi); (hfMag (m, 7000.0) > target ? lo : hi) = m; }
        return 0.5 * (lo + hi);
    }
    // first-order high shelf, top gain g = 1.5 x target, zero placed so that |H(7 kHz)| = target
    static double hfBoostTau (double T, double g)
    {
        double lo = 1e-7, hi = 1e-2;
        for (int i = 0; i < 80; ++i)
        {
            const double m = std::sqrt (lo * hi), x = 2.0 * kPi * 7000.0 * m;
            const double mag = std::sqrt ((1.0 + x * x) / (1.0 + x * x / (g * g)));
            (mag < T ? lo : hi) = m;
        }
        return std::sqrt (lo * hi);
    }
    // lfDb / hfDb: negative = cut, positive = boost. allowBoost = false clamps to the cut side (loop).
    void design (double lfDb, double hfDb, double fs, bool allowBoost = true)
    {
        if (! allowBoost) { lfDb = std::min (lfDb, 0.0); hfDb = std::min (hfDb, 0.0); }
        const double C6 = circuit::kC6, R8 = circuit::kR8;
        if (lfDb <= 0.0)
        {
            // H = (1 + s r2 C6) / (1 + r2/R8 + s r2 C6): the 1978 network, exact, up to its 10 dB
            double tau = rv2ForDb (std::min (-lfDb, 10.0)) * C6, g = 1.0 + tau / (C6 * R8);
            if (-lfDb > 10.0)
            {
                // beyond the 1978 range the turnover also climbs (206 -> 400 Hz at 15 dB), so the
                // extra cut is heard in the low end, not only below 40 Hz
                const double fp10 = g / (2.0 * kPi * tau), x = (std::min (-lfDb, 15.0) - 10.0) / 5.0;
                g = std::pow (10.0, std::min (-lfDb, 15.0) / 20.0);
                tau = g / (2.0 * kPi * (fp10 + (400.0 - fp10) * x));
            }
            lf.setAnalog (tau, 1.0, tau, g, prewarpK (150.0, fs));
        }
        else
        {
            const double r2 = rv2ForDb (lfDb);
            // reciprocal: H = (1 + r2/R8 + s r2 C6) / (1 + s r2 C6)
            lf.setAnalog (r2 * C6, 1.0 + r2 / R8, r2 * C6, 1.0, prewarpK (150.0, fs));
        }
        const double C7 = circuit::kC7, fw = std::min (7000.0, 0.45 * fs);
        if (hfDb <= 0.0)
        {
            const double r3 = rv3ForDb (-hfDb);
            // H = (1 + s R10 C7) / (1 + s (r3 + R9 + R10) C7)
            hf.setAnalog (circuit::kR10 * C7, 1.0, (r3 + circuit::kR9 + circuit::kR10) * C7, 1.0, prewarpK (fw, fs));
        }
        else
        {
            const double T = std::pow (10.0, hfDb / 20.0), g = 1.5 * T, tz = hfBoostTau (T, g);
            hf.setAnalog (tz, 1.0, tz / g, 1.0, prewarpK (fw, fs));
        }
    }
    inline double process (double x) noexcept { return hf.process (lf.process (x)); }
    void reset() noexcept { lf.reset(); hf.reset(); }
};

class Engine
{
public:
    // ---------------- set-up ----------------
    void prepare (double hostSampleRate)
    {
        hostFs = hostSampleRate;

        // analogue stages at the host rate, one set per clock (index 0 = 1978, 1 = MODERN CLOCK)
        designHP1 (inHP, circuit::kHpAdcHz, hostFs);                 // ADC input coupling (C9 / R13)
        for (int c = 0; c < 2; ++c)
        {
            const double sc = c == 0 ? 1.0 : std::min (2.0, 0.45 * hostFs / 7400.0);
            const double a = sc, a2 = sc * sc;
            sk[c].setAnalog (circuit::kSallenKey[0], circuit::kSallenKey[1], circuit::kSallenKey[2],
                             circuit::kSallenKey[3] / a2, circuit::kSallenKey[4] / a, circuit::kSallenKey[5],
                             prewarpK (std::min (6900.0 * sc, 0.45 * hostFs), hostFs));
            lpfIn[c].design (hostFs, sc);
            lpfOut[c][0].design (hostFs, sc); lpfOut[c][1].design (hostFs, sc);
        }
        designHP1 (outHP[0], circuit::kHpOutHz, hostFs);
        designHP1 (outHP[1], circuit::kHpOutHz, hostFs);

        // feedback loops (step-invariant DAC -> analogue -> ADC models at the machine clock)
        echoLoop[0].set (circuit::kEchoLoop);     reverbLoop[0].set (circuit::kReverbLoop);
        echoLoop[1].set (circuit::kEchoLoop32);   reverbLoop[1].set (circuit::kReverbLoop32);

        sincIn.build  (1.0);
        sincOut.build (0.94);

        smoothHost = 1.0 - std::exp (-1.0 / (0.020 * hostFs));
        bypassStep = 1.0 / (0.010 * hostFs);
        clkStep    = 1.0f / (float) (0.020 * hostFs);
        eqGlide    = 1.0 - std::exp (-16.0 / (0.025 * hostFs));

        latchedEcho = std::clamp (params.echoKnob, 1, 255);
        setClock (params.modernClock);
        reset();
        gRec = 1.0f;          // a fresh start records at once; only restarts while running fade in
        snapSmoothers();
    }

    // MODERN CLOCK: everything tied to the clock follows it; delay times (in ms) stay the same.
    void setClock (bool modern) noexcept
    {
        clk = modern ? 1 : 0;
        mul = modern ? 2 : 1;
        fsInt = kFs16 * mul;
        ratio = hostFs / fsInt;
        unit = kUnit * mul;
        memMask = kMemMax - 1;
        latency16 = (int) std::lround (SincTable::kHalf / ratio + kOutGuard + 2.5);   // + droop FIR (3) - true hold (0.5)
        smooth16 = 1.0 - std::exp (-1.0 / (0.020 * fsInt));
        xfStep = kXfStep / (float) mul;
        eqLoop.design (eqLf, eqHf, fsInt, false);
        echoS = prevEchoS = echoSamples();
        rebuildTaps (false);
    }

    void reset()
    {
        std::memset (mem, 0, sizeof (mem));
        std::memset (inRing, 0, sizeof (inRing));
        std::memset (outRingL, 0, sizeof (outRingL)); std::memset (outRingR, 0, sizeof (outRingR));
        std::memset (droopL, 0, sizeof (droopL)); std::memset (droopR, 0, sizeof (droopR));
        w = 0; nHost = -1; kOut = -1;
        tInInt = 0; tInFrac = 0.0;
        { const double u0 = -(SincTable::kHalf / ratio + kOutGuard); uInt = (int64_t) std::floor (u0); uFrac = u0 - (double) uInt; }
        inHP.reset(); eqIn.reset();
        for (int c = 0; c < 2; ++c) { sk[c].reset(); lpfIn[c].reset(); lpfOut[c][0].reset(); lpfOut[c][1].reset(); echoLoop[c].reset(); reverbLoop[c].reset(); }
        outHP[0].reset(); outHP[1].reset(); eqLoop.reset();
        for (int i = 0; i < 8; ++i) { modCount[i] = (i * 37) % 254; modAcc[i] = 0.0; }
        peakHold = 0.0f; holdCounter = 0;
        xfAud = xfTap = 1.0f;
        gRec = 0.0f;
        shEcho = shRev = shL = shR = 0.0;
    }

    // restart the digital machine (memory, converters, loops); used on a clock change
    void resetMachine() noexcept { reset(); }

    void setParams (const Params& p) noexcept
    {
        const bool audChange = p.audition != params.audition || p.audition2 != params.audition2 || p.x10 != params.x10;
        if (p.longProg != params.longProg) { prevLong = curLong; curLong = p.longProg; xfTap = 0.0f; }
        if (! eqSet)
        {
            eqLf = p.lfEqDb; eqHf = p.hfEqDb;
            eqIn.design (eqLf, eqHf, hostFs, true);
            eqLoop.design (eqLf, eqHf, fsInt, false);
            eqSet = true;
        }   // otherwise the EQ glides to the new setting in process() (no coefficient jumps, no clicks)
        if (p.power && ! params.power) reset();
        const bool x10Change = p.x10 != params.x10;
        params = p;
        if (x10Change) { prevEchoS = echoS; echoS = echoSamples(); xfEcho = 0.0f; }
        if (audChange || x10Change) rebuildTaps (true);
    }

    // echo tap length in samples at the machine clock (DELAY 10x multiplies the latched knob value)
    int echoSamples() const noexcept { return latchedEcho * unit * (params.x10 ? 10 : 1) + kEchoExtra * mul; }

    // The audition tap set: one or two programs of the same row. In DELAY 10x the ECHO and SPACE
    // REPEAT programs follow the echo time (ECHO = one repeat at the time; REPEAT n = n even steps).
    struct TapSet { int n = 0; int d[16] {}; int pair[16] {}; bool left[16] {}; float scale = 1.0f; };
    void buildTaps (TapSet& ts) const noexcept
    {
        ts.n = 0;
        const int a = std::clamp (params.audition, 0, 15);
        const int b = (params.audition2 >= 0 && params.audition2 <= 15 && params.audition2 != a
                       && (params.audition2 >> 3) == (a >> 3)) ? params.audition2 : -1;
        const int T = latchedEcho * unit * 10;
        for (int prog : { a, b })
        {
            if (prog < 0) continue;
            const AuditionProgram& ap = kAudition[prog];
            const bool follow = params.x10 && prog >= 12;
            for (int t = 0; t < 8; ++t)
            {
                // follow: exact even steps of the echo time (ECHO = 1, REPEAT n = n steps)
                const int steps = prog == 12 ? 1 : prog - 11;
                const int raw = follow ? (int) std::lround (std::round (ap.taps[t] * steps / 255.0) / steps * T) : ap.taps[t] * unit;
                ts.d[ts.n] = std::max (1, raw - latency16);
                ts.pair[ts.n] = t >> 1; ts.left[ts.n] = (t & 1) == 0; ++ts.n;
            }
        }
        ts.scale = b >= 0 ? 0.7071f : 1.0f;          // two programs: same loudness as one
    }
    void rebuildTaps (bool crossfade) noexcept
    {
        if (crossfade) { prevTaps = curTaps; xfAud = 0.0f; }
        buildTaps (curTaps);
        if (! crossfade) prevTaps = curTaps;
    }

    // PUSH TO SET: latch the ECHO DELAY TIME knob into the echo tap.
    void pushToSet() noexcept
    {
        const int v = std::clamp (params.echoKnob, 1, 255);
        if (v != latchedEcho)
        {
            latchedEcho = v; prevEchoS = echoS; echoS = echoSamples(); xfEcho = 0.0f;
            if (params.x10) rebuildTaps (true);
        }
    }
    int  getLatchedEcho() const noexcept { return latchedEcho; }
    bool echoPending()   const noexcept { return std::clamp (params.echoKnob, 1, 255) != latchedEcho; }
    float getPeakDb() const noexcept { return peakDb.load (std::memory_order_relaxed); }
    int latencyAt16k() const noexcept { return latency16; }

    // INPUT LEVEL: U2 gain with the pot loaded by R7 (37k), normalised so 5 = unity.
    static float inputGain (float dial) noexcept
    {
        static const double ref = loadedPot (0.5, circuit::kLoadInput);
        return (float) (loadedPot (std::clamp (dial, 0.0f, 10.0f) / 10.0, circuit::kLoadInput) / ref);
    }
    // FEEDBACK (dual-gang RV9): A gang into R25 (reverb), B gang into R26+47k (echo)
    static float reverbPot (float dial) noexcept { return (float) loadedPot (std::clamp (dial, 0.0f, 10.0f) / 10.0, circuit::kLoadReverb); }
    static float echoPot   (float dial) noexcept { return (float) loadedPot (std::clamp (dial, 0.0f, 10.0f) / 10.0, circuit::kLoadEcho); }

    // ---------------- audio ----------------
    void process (const float* inL, const float* inR, float* outL, float* outR, int n) noexcept
    {
        const float tgtIn    = inputGain (params.inputLevel);
        const float tgtDir   = directGain (params.directDial);
        const float tgtWet   = params.mixed ? 1.0f : 0.0f;
        const float tgtPower = params.power ? 1.0f : 0.0f;
        const float tgtOut   = std::pow (10.0f, std::clamp (params.outputDb, -24.0f, 12.0f) / 20.0f);
        const int   wantClk  = params.modernClock ? 1 : 0;

        for (int i = 0; i < n; ++i)
        {
            const float xl = inL[i], xr = inR ? inR[i] : inL[i];
            if ((++eqTick & 15) == 0 && (eqLf != params.lfEqDb || eqHf != params.hfEqDb))
            {
                // EQ glide: ~25 ms, coefficients redesigned every 16 samples
                const float k = (float) eqGlide;
                eqLf += k * (params.lfEqDb - eqLf); eqHf += k * (params.hfEqDb - eqHf);
                if (std::abs (eqLf - params.lfEqDb) < 0.02f) eqLf = params.lfEqDb;
                if (std::abs (eqHf - params.hfEqDb) < 0.02f) eqHf = params.hfEqDb;
                eqIn.design (eqLf, eqHf, hostFs, true);
                eqLoop.design (eqLf, eqHf, fsInt, false);
            }
            gIn  += (float) smoothHost * (tgtIn  - gIn);
            gDir += (float) smoothHost * (tgtDir - gDir);
            gWet += (float) smoothHost * (tgtWet - gWet);
            gOut += (float) smoothHost * (tgtOut - gOut);
            if (gPow < tgtPower) gPow = (float) std::min (1.0, gPow + bypassStep);
            else if (gPow > tgtPower) gPow = (float) std::max (0.0, gPow - bypassStep);
            // clock change: fade the wet side out (20 ms), restart the machine on the new clock, fade back in
            if (wantClk != clk) { gClk -= clkStep; if (gClk <= 0.0f) { gClk = 0.0f; setClock (wantClk == 1); resetMachine(); } }
            else if (gClk < 1.0f) gClk = std::min (1.0f, gClk + clkStep);

            float yl = xl, yr = xr;
            if (gPow > 0.0f)
            {
                // ---- input path to the converter: U2, Sallen-Key, summer (-1), LPF-1, U2 (-1), EQ, coupling
                // after a machine restart (clock change, power on) the converter input fades in over 20 ms,
                // so the fresh recording in memory starts smoothly and no tap reads a step
                if (gRec < 1.0f) gRec = std::min (1.0f, gRec + clkStep);
                double a = 0.5 * ((double) xl + (double) xr) * gIn * gRec;
                a = sk[clk].process (a);
                a = lpfIn[clk].process (a);
                a = eqIn.process (a);
                a = inHP.process (a);
                ++nHost;
                inRing[nHost & kRingMask] = (float) (-a);          // three inversions: memory = -input

                while (tInInt + SincTable::kHalf <= nHost)
                {
                    const float s = sincIn.interp (inRing, kRingMask, (int) tInInt, tInFrac);
                    tick16 (s);
                    tInFrac += ratio;
                    const double c = std::floor (tInFrac);
                    tInInt += (int64_t) c; tInFrac -= c;
                }

                // ---- 16 kHz -> host, LPF-2/3, output coupling
                const int base = (int) uInt;
                double wl = sincOut.interp (outRingL, kRingMask, base, uFrac);
                double wr = sincOut.interp (outRingR, kRingMask, base, uFrac);
                uFrac += 1.0 / ratio;
                { const double c = std::floor (uFrac); uInt += (int64_t) c; uFrac -= c; }
                wl = outHP[0].process (lpfOut[clk][0].process (wl)) * gClk;
                wr = outHP[1].process (lpfOut[clk][1].process (wr)) * gClk;

                // ---- U10 / U11: wet + DIRECT (direct stays analogue, full band)
                const float dl = xl * gIn * gDir, dr = xr * gIn * gDir;
                float ml = dl + gWet * (float) wl + noise() * kOutNoise;
                float mr = dr + gWet * (float) wr + noise() * kOutNoise;
                ml = opAmp (ml) * gOut; mr = opAmp (mr) * gOut;
                yl = gPow * ml + (1.0f - gPow) * xl;
                yr = gPow * mr + (1.0f - gPow) * xr;
            }
            outL[i] = yl;
            if (outR) outR[i] = yr;
        }
        if (! params.power) { peakHold = 0; peakDb.store (-120.0f, std::memory_order_relaxed); }
    }

    // ---- constants ----
    static constexpr double kOutGuard   = 18.0;
    static constexpr int    kEchoExtra  = 7;        // echo read pipeline (samples); fitted to hardware: 22 ms setting repeats every 22.47 ms
    #ifndef KS_SPEC_TRIM
      #define KS_SPEC_TRIM 1.09
    #endif
    // Factory-calibration trim on the LONG reverb loop: brings LONG / ROOM 4 / flat EQ to the published
    // 3.5 s at 500 Hz (circuit values alone give 3.0 s; within tolerance and tap-set uncertainty).
    // MEDIUM (reconstructed tap set, no published figure) runs at the pure circuit gain.
    static constexpr double kSpecTrim   = KS_SPEC_TRIM;
    #ifndef KS_SH_ALPHA
      #define KS_SH_ALPHA 0.90
    #endif
    // ADA-1 sample-and-holds are charged through 4051 multiplexers in a ~2 us slot: incomplete
    // settling makes each held value y += a (x - y), a gentle one-pole low-pass on every tap.
    static constexpr double kShAlpha    = KS_SH_ALPHA;
    static constexpr float  kModOffCap  = 0.97f;    // J1: max coherent loop gain allowed
    static constexpr float  kADNoise    = 6.0e-5f;  // analogue hiss ahead of the A/D
    static constexpr float  kOutNoise   = 1.5e-5f;  // output op-amp hiss

private:
    // ---------------- one sample of the 16 kHz machine ----------------
    inline void tick16 (float x) noexcept
    {
        // RV9 gangs, with the REVERB/ECHO switch (S2) selecting which wiper reaches the summer
        const float potR = params.reverb ? reverbPot (params.feedback) : 0.0f;
        const float potE = params.reverb ? 0.0f : echoPot (params.feedback);
        gRev += (float) smooth16 * (potR - gRev);
        gEch += (float) smooth16 * (potE - gEch);
        for (int p = 0; p < 4; ++p) gTap[p] += (float) smooth16 * (mixerGain (params.tapDial[p]) - gTap[p]);

        // ---- reverb feedback: 15 modulated taps summed on ADA-1 (inverting), shaped on ANA-1
        double fb = 0.0;
        if (gRev > 1e-6f)
        {
            double sum = readReverbSum (curLong);
            if (xfTap < 1.0f) { sum = xfTap * sum + (1.0f - xfTap) * readReverbSum (prevLong); xfTap = std::min (1.0f, xfTap + xfStep); }
            shRev += kShAlpha * (sum - shRev); sum = shRev;
            double g = circuit::kTapSumGain * circuit::kReverbGain * (curLong ? kSpecTrim : 1.0) * gRev;
            if (params.modOff) g = std::min (g, (double) kModOffCap / 15.0);   // keep J1 below runaway
            fb += reverbLoop[clk].process (-g * sum);               // (-)(-)(-) = negative feedback
        }
        else reverbLoop[clk].process (0.0);

        // ---- echo feedback: one tap, RV9B, summer (-) and U2 (-) => non-inverting
        {
            double e = mem[(w - echoS) & memMask];
            if (xfEcho < 1.0f)
            {
                e = xfEcho * e + (1.0f - xfEcho) * mem[(w - prevEchoS) & memMask];
                xfEcho = std::min (1.0f, xfEcho + xfStep);
            }
            shEcho += kShAlpha * (e - shEcho); e = shEcho;
            fb += echoLoop[clk].process (circuit::kEchoGain * gEch * e);
        }

        // ---- the feedback passes the same EQ as the input, then the converter
        fb = eqLoop.process (fb);
        double s = (double) x + fb + noise() * kADNoise;
        meter ((float) s);
        // Subtractive dither: a uniform offset of one code step is added before the converter and taken off
        // again, so the quantisation error no longer follows the signal (no grit or crackle on quiet tails)
        // while the noise floor stays where the 11-bit converter puts it. (A liberty: the hardware had none.)
        {
            const float a = std::abs ((float) s) * 3840.0f;
            const int c = a >= 1792.0f ? 3 : a >= 768.0f ? 2 : a >= 256.0f ? 1 : 0;
            rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
            const float d = ((float) (rng & 0xffffff) / 16777215.0f - 0.5f) * kStep[c] * kS;
            mem[w] = quantize ((float) s + d) - d;
        }

        // ---- audition taps -> mixer (odd taps left, even taps right) -> S/H droop
        float L = 0.0f, R = 0.0f;
        readAudition (curTaps, L, R);
        if (xfAud < 1.0f)
        {
            float pl = 0.0f, pr = 0.0f;
            readAudition (prevTaps, pl, pr);
            L = xfAud * L + (1.0f - xfAud) * pl;
            R = xfAud * R + (1.0f - xfAud) * pr;
            xfAud = std::min (1.0f, xfAud + xfStep);
        }
        shL += kShAlpha * (L - shL); shR += kShAlpha * (R - shR);
        L = droop (droopL, (float) shL);
        R = droop (droopR, (float) shR);
        ++kOut;
        outRingL[kOut & kRingMask] = L;
        outRingR[kOut & kRingMask] = R;

        w = (w + 1) & memMask;
        stepModulation();
    }

    inline double readReverbSum (bool longProg) const noexcept
    {
        const ReverbProgram& rp = longProg ? kReverbLong : kReverbMedium;
        double sum = 0.0;
        for (int i = 0; i < 15; ++i)
        {
            const int mod = (i + 1) >> 1;                     // 0 = solo, 1..7 = pairs
            const int c = modCount[mod];
            auto tri = [&] (int cc) { int m = cc <= 127 ? cc : 254 - cc; if (i > 0 && (i & 1) == 0) m = 127 - m; return m; };   // triangle 0..127..1
            // The counter steps one word at a time; instead of jumping (which ticks audibly), the read point
            // glides to the next word over the step period, on exactly the same trajectory.
            const double frac = params.modOff ? 0.0 : std::min (1.0, modAcc[mod] / stepEv[mod]);
            const double m = tri (c) + (tri ((c + 1) % 254) - tri (c)) * frac;
            const double d = rp.base[i] * unit + m * mul;
            const int di = (int) d; const float fr = (float) (d - di);
            sum += mem[(w - di) & memMask] * (1.0f - fr) + mem[(w - di - 1) & memMask] * fr;
        }
        return sum;
    }

    inline void readAudition (const TapSet& ts, float& L, float& R) const noexcept
    {
        float l = 0.0f, r = 0.0f;
        for (int t = 0; t < ts.n; ++t)
        {
            const float v = mem[(w - ts.d[t]) & memMask] * gTap[ts.pair[t]];
            if (ts.left[t]) l += v; else r += v;
        }
        L += l * ts.scale; R += r * ts.scale;
    }

    inline void stepModulation() noexcept
    {
        if (params.modOff) { for (int p = 0; p < 8; ++p) { modCount[p] = 0; modAcc[p] = 0.0; } return; }
        const ReverbProgram& rp = curLong ? kReverbLong : kReverbMedium;
        for (int p = 0; p < 8; ++p)
        {
            const double stepEvery = rp.periodSec[p] * fsInt / 254.0;   // one word per step (interpolated in the read)
            stepEv[p] = stepEvery;
            modAcc[p] += 1.0;
            if (modAcc[p] >= stepEvery) { modAcc[p] -= stepEvery; modCount[p] = (modCount[p] + 1) % 254; }
        }
    }

    // A/D + D/A: 11-bit sign + 2 chord bits + 8-bit mantissa with pedestal DAC (service manual)
    static constexpr float kS = 1.0f / 3840.0f;
    static constexpr float kPed[4]  = { 0.0f, 256.0f, 768.0f, 1792.0f };
    static constexpr float kStep[4] = { 1.0f, 2.0f, 4.0f, 8.0f };
    static constexpr float kPedErr[4]  = { 0.0f, 0.30f, -0.55f, 0.90f };
    static constexpr float kStepErr[4] = { 0.0f, 0.0012f, -0.0009f, 0.0006f };
    static inline float quantize (float x) noexcept
    {
        float a = std::abs (x) * 3840.0f;
        int c = a >= 1792.0f ? 3 : a >= 768.0f ? 2 : a >= 256.0f ? 1 : 0;
        int m = (int) std::lround ((a - kPed[c]) / kStep[c]);
        if (m > 255) { if (c < 3) { ++c; m = 0; } else m = 255; }
        if (m < 0) m = 0;
        const float mag = kPed[c] + kPedErr[c] + (float) m * kStep[c] * (1.0f + kStepErr[c]);
        return std::copysign (mag * kS, x);
    }

    static inline float droop (float* z, float x) noexcept
    {
        // 7-tap FIR: sin(x)/x of the 62.5 us sample-and-hold
        for (int i = 6; i > 0; --i) z[i] = z[i - 1];
        z[0] = x;
        double y = 0.0;
        for (int i = 0; i < 7; ++i) y += circuit::kDroopFir[i] * z[i];
        return (float) y;
    }

    static inline float opAmp (float x) noexcept
    {
        const float a = std::abs (x);
        if (a <= 1.0f) return x;
        return std::copysign (1.0f + std::tanh (a - 1.0f), x);
    }

    inline void meter (float s) noexcept
    {
        const float a = std::abs (s);
        if (a >= peakHold) { peakHold = a; holdCounter = (int) (0.5 * fsInt); }
        else if (holdCounter > 0) --holdCounter;
        else peakHold *= 0.99930f;
        if ((w & 255) == 0)
            peakDb.store (peakHold > 1e-6f ? 20.0f * std::log10 (peakHold) : -120.0f, std::memory_order_relaxed);
    }

    inline float noise() noexcept
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        const float u1 = (float) (rng & 0xffff) / 65535.0f - 0.5f;
        const float u2 = (float) ((rng >> 16) & 0xffff) / 65535.0f - 0.5f;
        return (u1 + u2) * 2.449f;
    }

    void snapSmoothers()
    {
        gIn = inputGain (params.inputLevel); gDir = directGain (params.directDial);
        gWet = params.mixed ? 1.0f : 0.0f; gPow = params.power ? 1.0f : 0.0f;
        gOut = std::pow (10.0f, std::clamp (params.outputDb, -24.0f, 12.0f) / 20.0f);
        gRev = params.reverb ? reverbPot (params.feedback) : 0.0f;
        gEch = params.reverb ? 0.0f : echoPot (params.feedback);
        for (int p = 0; p < 4; ++p) gTap[p] = mixerGain (params.tapDial[p]);
        curLong = prevLong = params.longProg;
        echoS = prevEchoS = echoSamples();
        rebuildTaps (false);
        eqLf = params.lfEqDb; eqHf = params.hfEqDb;
        eqIn.design (eqLf, eqHf, hostFs, true);
        eqLoop.design (eqLf, eqHf, fsInt, false);
        eqSet = true;
        gClk = 1.0f;
    }

    // ---------------- state ----------------
    static constexpr int   kRingSize = 64, kRingMask = kRingSize - 1;
    static constexpr float kXfStep = 1.0f / 240.0f;   // 15 ms tap crossfades at 16 kHz

    Params params;
    double hostFs = 48000.0, ratio = 48000.0 / kFs16;
    double smoothHost = 0.01, smooth16 = 0.01, bypassStep = 0.001;

    float mem[kMemMax] {};
    int   w = 0;

    float inRing[kRingSize] {};
    float outRingL[kRingSize] {}, outRingR[kRingSize] {};
    float droopL[7] {}, droopR[7] {};
    int64_t nHost = -1, kOut = -1;
    int64_t tInInt = 0;  double tInFrac = 0.0;
    int64_t uInt = 0;    double uFrac = 0.0;
    int latency16 = 0;

    Biquad sk[2];
    CircuitLPF lpfIn[2], lpfOut[2][2];
    CircuitEQ eqIn, eqLoop;
    OnePole inHP, outHP[2];
    SosCascade<circuit::kEchoLoopN> echoLoop[2];
    SosCascade<circuit::kReverbLoopN> reverbLoop[2];
    static_assert (circuit::kEchoLoopN == circuit::kEchoLoop32N && circuit::kReverbLoopN == circuit::kReverbLoop32N, "loop orders");
    int clk = 0, mul = 1, unit = kUnit, memMask = kMemSize - 1;
    double fsInt = kFs16;
    float gRec = 1.0f, gClk = 1.0f, clkStep = 0.004f, xfStep = 1.0f / 48.0f;
    bool eqSet = false;
    float eqLf = 0.0f, eqHf = 0.0f; double eqGlide = 0.05; unsigned eqTick = 0;
    SincTable sincIn, sincOut;

    int    modCount[8] {};
    double modAcc[8] {};
    double stepEv[8] { 1, 1, 1, 1, 1, 1, 1, 1 };

    TapSet curTaps, prevTaps;
    int echoS = 120 * kUnit + kEchoExtra, prevEchoS = 120 * kUnit + kEchoExtra;
    bool curLong = true, prevLong = true;
    float xfAud = 1.0f, xfTap = 1.0f, xfEcho = 1.0f;
    int latchedEcho = 120;

    float gIn = 1, gDir = 1, gWet = 1, gPow = 1, gOut = 1, gRev = 0, gEch = 0;
    double shEcho = 0, shRev = 0, shL = 0, shR = 0;
    float gTap[4] { 1, 1, 1, 1 };

    float peakHold = 0.0f; int holdCounter = 0;
    std::atomic<float> peakDb { -120.0f };
    uint32_t rng = 0x2468ace1u;
};

} // namespace ks282
