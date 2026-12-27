// Knight Station KNS 282 — program tables
// Knightsnare. All code original.
//
// Address units: the SST-282 addresses its 4096-word memory with an 8-bit
// "millisecond" field (high bits) plus a 7-bit modulation field (low bits).
// One unit = 16 samples at 16,384 Hz = 0.977 ms. Tables below are in units.
#pragma once

namespace ks282
{

// ---------------------------------------------------------------------------
// Reverberation (feedback) taps.
// Each tap sweeps a triangle of 0..127 samples (~8 ms p-p), one sample per step,
// no smoothing; pairs move in opposite directions (US 4,268,717, ADS-1 XOR logic).
// ---------------------------------------------------------------------------
struct ReverbProgram
{
    int   base[15];        // tap 0 is the unpaired tap; taps (1,2), (3,4) ... are complementary pairs
    float periodSec[8];    // modulator 0 = solo tap, modulators 1..7 = the pairs
};

// LONG: the production machine reads 15 feedback taps (service manual: 24 taps = 15 reverb
// + 8 audition + 1 echo; ANA-1 input "R1-15"). Patent US 4,268,717 lists 16; the production
// set keeps 47 ms as the unpaired tap and seven pairs from 120..247 ms (gaps narrowing 73 -> 3 ms).
// The 134 ms tap is the one left out (the only choice that keeps the spacing monotonic).
static const ReverbProgram kReverbLong =
{
    { 47, 120, 146, 158, 169, 180, 190, 200, 209, 217, 225, 233, 240, 244, 247 },
    { 1.5f, 1.6f, 1.8f, 2.1f, 2.3f, 3.3f, 5.5f, 8.2f }
};

// MEDIUM: not published; reconstructed as the same structure on a ~0.6x shorter loop.
static const ReverbProgram kReverbMedium =
{
    { 29, 72, 88, 95, 101, 108, 114, 120, 125, 130, 135, 140, 144, 146, 148 },
    { 1.5f, 1.6f, 1.8f, 2.1f, 2.3f, 3.3f, 5.5f, 8.2f }
};

// ---------------------------------------------------------------------------
// Audition delay programs (8 taps each; odd taps -> LEFT, even taps -> RIGHT).
// Index 0..7  = upper row: ROOMS 1-4, COMBS 6, 10, 22, 38
// Index 8..15 = lower row: FATTY, CLOUD, SLAP 1, SLAP 2, ECHO, SPACE REPEATS 2, 3, 4
// The original PROM contents are unpublished. ROOM 3 uses the patent's own
// fixed-tap set verbatim; the rest are built from the owner's-manual
// descriptions (max delays, spacing, cluster positions, L/R motion).
// ---------------------------------------------------------------------------
struct AuditionProgram
{
    const char* name;
    int taps[8];
};

static const AuditionProgram kAudition[16] =
{
    // ROOMS — semi-random early reflections, longest at taps 7&8
    { "ROOM 1",  {  20,  25,  45,  37,  58,  53,  63,  70 } },   // ~70 ms max
    { "ROOM 2",  {  37,  48,  83,  69, 106,  98, 117, 130 } },
    { "ROOM 3",  {  60,  77, 137, 112, 175, 160, 190, 212 } },   // patent fixed taps 17-24
    { "ROOM 4",  {  73,  92, 166, 134, 210, 193, 228, 255 } },   // 255 ms max

    // COMBS — L taps at k*N, R taps interlaced at k*N + N/2 (summing L+R halves the spacing)
    { "COMB 6",  {   6,   9,  12,  15,  18,  21,  24,  27 } },
    { "COMB 10", {  10,  15,  20,  25,  30,  35,  40,  45 } },
    { "COMB 22", {  22,  33,  44,  55,  66,  77,  88,  99 } },
    { "COMB 38", {  38,  57,  76,  95, 114, 133, 152, 171 } },

    // DELAY CLUSTERS — tight randomised clusters at progressively later times
    { "FATTY",   {   7,  10,  16,  19,  23,  29,  32,  38 } },   // all under ~40 ms
    { "CLOUD",   {  44,  49,  53,  60,  64,  71,  76,  82 } },
    { "SLAP 1",  {  92,  96, 101, 104, 109, 113, 117, 122 } },
    { "SLAP 2",  { 143, 147, 150, 156, 159, 164, 168, 173 } },
    // ECHO — "a single repeat": all eight taps on one address, so it is one clean echo, not a smear
    { "ECHO",    { 255, 255, 255, 255, 255, 255, 255, 255 } },

    // SPACE REPEATS — even spacing over 0..255 ms. Each repeat sits on one address (no smearing).
    // Tap pairs 1&3 and 2&4 play different repeats, so the TAPS pots pick which repeats you hear.
    { "REPEAT 2", { 128, 255, 255, 128, 128, 255, 255, 128 } },  // pairs 1,3: L then R; pairs 2,4: R then L
    { "REPEAT 3", {  85, 170, 170, 255,  85, 170, 170, 255 } },  // L, centre, R
    { "REPEAT 4", {  64, 128, 191, 255,  64, 128, 191, 255 } },  // L, R, L, R
};

} // namespace ks282
