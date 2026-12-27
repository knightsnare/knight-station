# Knight Station KNS 282 — factory preset designer (300 presets)
# Each preset is written as panel settings. Output trim is filled in later by
# validate_presets.py so every preset plays back at the same loudness as the dry signal.
import json, os, math

R1, R2, R3, R4, C6, C10, C22, C38, FAT, CLD, SL1, SL2, ECH, RP2, RP3, RP4 = range(16)
INF = None  # mixer pot at ∞

def P(name, prog, fb=0.0, long=False, taps=(-9, -9, -9, -9), lf=0, hf=0, inp=5.0,
      direct=0.0, echo=None, modoff=False, mixed=True):
    return dict(name=name, prog=prog, fb=fb, long=long, taps=taps, lf=lf, hf=hf, inp=inp,
                direct=direct, echo=echo, modoff=modoff, mixed=mixed)

def note_name(f):
    names = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B']
    n = round(12 * math.log2(f / 440.0)) + 57
    return f"{names[n % 12]}{n // 12}"

BANK = {}

BANK['Rooms & Ambience'] = [
    P('Small Booth', R1, 3, taps=(-9, -9, -12, -15), lf=3, hf=2),
    P('Tight Live Room', R1, 4, taps=(-9, -9, -9, -12), lf=2, hf=1),
    P('Wood Room', R2, 4.5, taps=(-12, -9, -9, -12), lf=4, hf=4),
    P('Bright Tile Room', R1, 5, taps=(-9, -9, -9, -9), lf=2),
    P('Studio A 1978', R2, 5, taps=(-9, -9, -12, -12), lf=3, hf=2),
    P('Garage', R2, 5.5, taps=(-6, -9, -9, -12), lf=1, inp=6),
    P('Basement Club', R2, 5, True, (-12, -9, -9, -9), lf=5, hf=5),
    P('Drum Room Air', R1, 3.5, taps=(-12, -12, -12, -12), lf=5, hf=1),
    P('Stairwell', R3, 6, taps=(-12, -9, -9, -6), lf=2),
    P('Bathroom Tiles', R1, 6, taps=(-6, -9, -9, -12), lf=4),
    P('Small Chamber', R2, 5, taps=(-12, -12, -9, -9), lf=3, hf=3),
    P('Dead Room Fill', FAT, 2, taps=(-12, -12, -15, -18), lf=4, hf=4),
    P('Cloud Room', CLD, 4, taps=(-12, -9, -9, -12), lf=3, hf=3),
    P('Kitchen', R1, 4.5, taps=(-9, -12, -9, -12), lf=2, hf=1),
    P('Rehearsal Space', R2, 4, taps=(-9, -9, -12, -12), lf=4, hf=2),
    P('Living Room', R1, 3, taps=(-12, -12, -12, -15), lf=5, hf=5),
    P('Classroom', R2, 5, taps=(-12, -9, -12, -9), lf=3, hf=2),
    P('Gymnasium', R4, 6.5, True, (-15, -12, -9, -9), lf=2, hf=3),
    P('Locker Room', R2, 5.5, taps=(-9, -9, -9, -9), lf=3),
    P('Concrete Box', R1, 6.5, taps=(-9, -9, -12, -12), lf=1, inp=6),
    P('Velvet Room', R2, 4, taps=(-12, -12, -9, -12), lf=5, hf=7),
    P('Ambience Short', R1, 2, taps=(-12, -12, -12, -12), lf=5, hf=3),
    P('Ambience Wide', R2, 2.5, taps=(-9, -12, -12, -9), lf=5, hf=3),
    P('Early Reflections', R3, 0, taps=(-9, -9, -9, -9), lf=3, hf=2),
    P('Room 4 Reflections', R4, 0, taps=(-12, -9, -9, -9), lf=3, hf=3),
    P('Low Ceiling', R1, 5, taps=(-6, -9, -12, -15), lf=2, hf=4),
    P('Attic', R2, 4.5, taps=(-9, -9, -9, -12), lf=4, hf=6),
    P('Medium Room Classic', R2, 5, taps=(-6, -6, -6, -6)),
]

BANK['Halls & Large Spaces'] = [
    P('Space Station Hall', R4, 8, True, (-12, -9, -9, -6), lf=3, hf=3),
    P('Concert Hall 78', R4, 7.5, True, (-15, -12, -9, -6), lf=4, hf=4),
    P('Cathedral', R4, 9.5, True, (-18, -12, -9, -6), lf=2, hf=5),
    P('Dark Hall', R4, 8, True, (-12, -9, -9, -9), lf=3, hf=8),
    P('Bright Hall', R3, 7.5, True, (-12, -9, -9, -9), lf=5),
    P('Pre-Delay Hall', R4, 7.5, True, (INF, -12, -9, -6), lf=4, hf=3),
    P('Arena', R4, 8.5, True, (INF, INF, -9, -6), lf=3, hf=4),
    P('Long Room 4 Wash', R4, 9, True, (-9, -9, -9, -9), lf=2, hf=2),
    P('Grain Silo', R3, 9.2, True, (-9, -12, -9, -9), lf=1, hf=1),
    P('Parking Garage', R3, 8, False, (-9, -9, -9, -9), lf=2, inp=6),
    P('Tunnel', R4, 8.8, True, (-12, -12, -6, -6), lf=5, hf=6),
    P('Empty Theatre', R3, 8, True, (-12, -9, -9, -9), lf=4, hf=3),
    P('Stone Church', R4, 9.4, True, (-15, -12, -9, -9), lf=3, hf=2),
    P('Infinite Corridor', R4, 10, True, (-18, -15, -9, -6), lf=4, hf=5),
    P('Warm Hall', R3, 7, True, (-12, -9, -12, -9), lf=6, hf=6),
    P('Medium Hall', R3, 7.5, False, (-9, -9, -9, -9), lf=4, hf=3),
    P('Ice Palace', R4, 9, True, (-12, -9, -9, -9), lf=6),
    P('Water Tank', R3, 9, False, (-9, -9, -9, -12), lf=2, hf=1),
    P('Canyon Ricochet', RP2, 7, True, (-9, -9, -9, -9), lf=4, hf=4),
    P('Hangar', R4, 9, True, (-12, -9, -9, -9), lf=1, hf=3),
    P('Mausoleum', R4, 9.6, True, (-15, -12, -12, -9), lf=2, hf=7),
    P('Nebula Hall', CLD, 9, True, (-12, -9, -9, -9), lf=5, hf=4),
    P('Steel Sheet Hall', R3, 8.5, True, (-9, -9, -12, -12), lf=6),
    P('Opera House', R4, 7.8, True, (-15, -12, -9, -9), lf=4, hf=4),
    P('Back Of The Hall', R4, 8, True, (INF, INF, -12, -6), lf=4, hf=6, direct=-6),
    P('Endless Room 3', R3, 10, True, (-12, -12, -12, -12), lf=3, hf=3),
]

BANK['Vocals'] = [
    P('Vocal Room', R2, 4.5, taps=(-12, -12, -12, -12), lf=6, hf=3),
    P('Vocal Hall', R4, 7, True, (-18, -12, -12, -9), lf=7, hf=4),
    P('Lead Vocal Shine', R3, 6.5, False, (-15, -12, -12, -12), lf=7, hf=1),
    P('Vocal Slap 50s', SL1, 1.5, taps=(-9, -9, -12, -12), lf=6, hf=4),
    P('Doubled Lead', FAT, 0, taps=(-9, -9, -12, -12), lf=5, hf=2),
    P('Choir Loft', R4, 8.5, True, (-15, -12, -9, -9), lf=6, hf=5),
    P('Ballad Hall', R4, 8, True, (-18, -15, -12, -9), lf=6, hf=3),
    P('Soul Room', R2, 5, taps=(-12, -9, -12, -12), lf=5, hf=4),
    P('Whisper Space', CLD, 5, taps=(-12, -12, -9, -9), lf=7, hf=2),
    P('Gospel Hall', R3, 7.5, True, (-12, -12, -12, -9), lf=5, hf=3),
    P('Backing Vox Wide', FAT, 2, taps=(-12, -9, -9, -12), lf=6, hf=3),
    P('Rap Vocal Slap', SL1, 0, taps=(-12, -15, -15, -18), lf=6, hf=5),
    P('Vocal Echo Room', R1, 5, taps=(-9, -12, -12, -12), lf=6, hf=5, echo=200),
    P('Vocal Throw', RP2, 6, True, (-9, -9, -9, -9), lf=7, hf=4),
    P('Radio Voice', C10, 0, taps=(-12, -12, -15, -15), lf=9, hf=6, inp=6.5),
    P('Intimate', R1, 3, taps=(-15, -15, -15, -15), lf=7, hf=4),
    P('Vocal Chamber', R2, 6, taps=(-12, -12, -12, -12), lf=6, hf=2),
    P('Dream Pop Vocal', CLD, 8.5, True, (-12, -9, -9, -9), lf=6, hf=4),
    P('Vocal Ambience', R1, 2.5, taps=(-12, -12, -15, -15), lf=7, hf=2),
    P('Long Vocal Tail', R4, 9, True, (-18, -15, -12, -9), lf=7, hf=5),
    P('Harmony Thickener', FAT, 0, taps=(-6, -9, -12, -15), lf=6, hf=3),
    P('Party Line', R1, 5, taps=(-9, -9, -12, -12), lf=10, hf=10, inp=6, echo=180),
    P('Spoken Word Room', R1, 2, taps=(-15, -15, -15, -18), lf=6, hf=2),
    P('Vocal Repeats', RP3, 4, taps=(-9, -9, -9, -9), lf=6, hf=4, echo=255),
]

BANK['Drums & Percussion'] = [
    P('Fatty Snare', FAT, 3, taps=(-6, -6, -9, -9), lf=5, hf=2),
    P('Big Snare Room', R2, 6, taps=(-9, -9, -9, -9), lf=5, hf=2),
    P('Kick Thump Room', R1, 2.5, taps=(-12, -12, -15, -15), hf=6),
    P('Drum Bus Glue', R1, 2, taps=(-15, -15, -15, -18), lf=4, hf=3),
    P('Tom Boom', R2, 6, True, (-9, -9, -12, -12), lf=2, hf=5),
    P('Overhead Air', R1, 3, taps=(-12, -12, -12, -12), lf=8),
    P('Snare Slap', SL1, 2, taps=(-9, -9, -12, -12), lf=6, hf=2),
    P('80s Snare Hall', R4, 7, True, (-9, -9, -9, -9), lf=6, hf=1),
    P('Dense Fatty Burst', FAT, 4, taps=(-6, -6, -6, -9), lf=4, hf=3),
    P('Percussion Room', R1, 4, taps=(-12, -9, -9, -12), lf=6),
    P('Hand Claps Wide', FAT, 3, taps=(-9, -6, -6, -9), lf=6),
    P('Kit In A Garage', R2, 5, taps=(-9, -9, -9, -12), lf=3, hf=1, inp=6.5),
    P('Breakbeat Room', R1, 4.5, taps=(-9, -9, -12, -12), lf=4, hf=3, inp=6.5),
    P('Drum Ricochet', RP4, 3, taps=(-12, -12, -12, -12), lf=5, hf=3),
    P('Hi-Hat Shimmer', C6, 2, taps=(-15, -15, -15, -15), lf=9),
    P('Cowbell Space', R2, 5, taps=(-12, -12, -12, -12), lf=7, hf=2),
    P('Rimshot Echo', SL2, 1, taps=(-9, -12, -12, -12), lf=5, hf=3),
    P('Live Room Ambient', R2, 3.5, taps=(-12, -12, -12, -12), lf=4, hf=2),
    P('Snare Shine', R3, 6, taps=(-12, -12, -12, -12), lf=6),
    P('Dub Snare', R1, 6.5, taps=(-6, -9, -12, -12), lf=6, hf=6, echo=255),
    P('Toms Cloud', CLD, 5, taps=(-9, -9, -9, -9), lf=3, hf=5),
    P('Kick Fattener', FAT, 0, taps=(-12, -15, -18, INF), hf=8),
    P('Stadium Drums', R4, 8, True, (-12, -9, -9, -9), lf=4, hf=3),
    P('Tiny Kit', R1, 1.5, taps=(-15, -15, -18, -18), lf=5, hf=3),
    P('Brush Kit Room', R2, 4, taps=(-12, -12, -12, -12), lf=5, hf=5),
    P('Drum Machine Space', R2, 5.5, True, (-9, -9, -9, -9), lf=5, hf=1, inp=5.5),
    P('Conga Room', R1, 3.5, taps=(-12, -9, -12, -12), lf=4, hf=2),
    P('Boingy Snare', R1, 6, taps=(-12, -12, -12, -12), lf=6, hf=4, echo=18),
]

BANK['Guitar'] = [
    P('Rockabilly Slap', SL1, 0, taps=(-9, -9, -12, -12), lf=5, hf=3),
    P('Surf Drip', R1, 7, taps=(-12, -12, -12, -12), lf=6, hf=2, echo=24),
    P('Clean Double', FAT, 0, taps=(-9, -6, -9, -12), lf=5, hf=2),
    P('Lead Guitar Hall', R4, 7, True, (-15, -12, -9, -9), lf=6, hf=4),
    P('Shoegaze Wall', CLD, 9.5, True, (-9, -9, -9, -9), lf=5, hf=3, inp=6.5),
    P('Eighth Echo 120 BPM', R1, 5, taps=(-9, -12, -12, -12), lf=5, hf=5, echo=250),
    P('Ambient Swells', R4, 9, True, (-18, -12, -9, -9), lf=6, hf=5),
    P('Country Slap', SL2, 0, taps=(-9, -12, -12, -12), lf=6, hf=4),
    P('Stereo Ping Pong', RP2, 6, taps=(-9, -9, -9, -9), lf=5, hf=5, echo=250),
    P('Garage Amp Room', R2, 5, taps=(-9, -9, -9, -12), lf=4, hf=2, inp=6.5),
    P('Funk Room', R1, 2.5, taps=(-12, -12, -12, -15), lf=6, hf=2),
    P('Acoustic Body', R1, 3, taps=(-12, -12, -12, -12), lf=6, hf=2),
    P('Acoustic Hall', R3, 7, True, (-15, -12, -12, -9), lf=6, hf=4),
    P('Triple Repeat', RP3, 3, taps=(-9, -9, -9, -9), lf=5, hf=4),
    P('Dub Skank', RP4, 6.5, taps=(-9, -9, -9, -9), lf=7, hf=6, echo=180),
    P('Frozen Flange', C10, 0, taps=(-6, -6, -6, -6), lf=4),
    P('Psychedelic Wash', CLD, 9, True, (-9, -9, -9, -9), lf=5, hf=2, direct=-3),
    P('Twang Echo', SL1, 4, taps=(-9, -9, -12, -12), lf=6, hf=4, echo=140),
    P('Wide Rhythm Double', CLD, 0, taps=(-9, -9, -9, -9), lf=6, hf=3),
    P('Solo Spotlight', SL1, 6, True, (-12, -12, -12, -12), lf=6, hf=4),
]

BANK['Keys & Synths'] = [
    P('Rhodes Room', R2, 5, taps=(-12, -12, -12, -12), lf=5, hf=4),
    P('Piano Hall', R4, 7.5, True, (-15, -12, -12, -9), lf=5, hf=4),
    P('Pad Infinity', R4, 10, True, (-12, -9, -9, -9), lf=5, hf=5),
    P('Synth Brass Space', R3, 7, True, (-12, -9, -9, -9), lf=5, hf=2),
    P('Arp Repeats', RP4, 5, taps=(-9, -9, -9, -9), lf=5, hf=3, echo=125),
    P('Organ Room', R2, 5.5, taps=(-9, -12, -9, -12), lf=6, hf=4),
    P('Lead Synth Echo', R2, 6, taps=(-9, -12, -12, -12), lf=6, hf=3, echo=250),
    P('Analog Strings Hall', R4, 8.5, True, (-12, -12, -9, -9), lf=6, hf=4),
    P('Clav Slap', SL1, 0, taps=(-9, -9, -12, -12), lf=6, hf=2),
    P('Bell Comb', C22, 5, True, (-12, -12, -12, -12), lf=6),
    P('Vintage Keys Air', R1, 3, taps=(-12, -12, -12, -12), lf=6, hf=3),
    P('Wurli Cloud', CLD, 5.5, taps=(-9, -9, -9, -12), lf=5, hf=4),
    P('Synth Pluck Space', RP3, 5, taps=(-9, -9, -9, -9), lf=5, hf=3),
    P('Cosmic Pad', CLD, 9.6, True, (-9, -9, -9, -9), lf=6, hf=6),
    P('Tape Choir Hall', R4, 8, True, (-12, -12, -9, -9), lf=6, hf=7),
    P('Harpsichord Chamber', R2, 5.5, taps=(-12, -12, -12, -12), lf=6, hf=1),
    P('Chord Smear', R3, 9.5, True, (-9, -9, -9, -9), lf=5, hf=3),
    P('Sequence Ricochet', RP2, 5, taps=(-9, -9, -9, -9), lf=6, hf=4, echo=180),
    P('Choir Pad Space', R4, 9, True, (-15, -12, -9, -9), lf=5, hf=3),
    P('80s Poly Wash', R3, 8.5, True, (-12, -12, -9, -9), lf=5, hf=1),
]

BANK['Bass'] = [
    P('Bass Room Tight', R1, 2, taps=(-15, -15, -18, -18), lf=9, hf=4),
    P('Bass Fattener', FAT, 0, taps=(-12, -12, -15, -18), lf=8, hf=5),
    P('Dub Bass Space', R1, 4, taps=(-12, -12, -15, -15), lf=8, hf=7, echo=200),
    P('Bass Slap Back', SL1, 0, taps=(-12, -12, -15, -15), lf=8, hf=4),
    P('Synth Bass Air', R2, 3, taps=(-15, -15, -15, -15), lf=10, hf=2),
    P('Upright Bass Room', R1, 3.5, taps=(-12, -12, -15, -15), lf=7, hf=5),
    P('Bass Comb Growl', C6, 0, taps=(-9, -12, -12, -12), lf=6, hf=3, inp=6),
    P('Funk Bass Pocket', R1, 2.5, taps=(-15, -15, -15, -15), lf=9, hf=3),
]

BANK['Doubling & Thickening'] = [
    P('Fatty', FAT, 0, taps=(-6, -6, -6, -6)),
    P('Fatty Light', FAT, 0, taps=(-12, -12, -12, -12)),
    P('Fatty Wide', FAT, 0, taps=(-12, -9, -6, -6)),
    P('Cloud Double', CLD, 0, taps=(-9, -9, -9, -9)),
    P('Cloud Thin', CLD, 0, taps=(-12, -12, -15, -15), lf=5, hf=3),
    P('ADT 1978', FAT, 0, taps=(INF, -9, -9, INF)),
    P('Room 1 Thickener', R1, 0, taps=(-9, -9, -9, -9), lf=4, hf=2),
    P('Room 2 Spread', R2, 0, taps=(-12, -9, -9, -12)),
    P('Quad Track', FAT, 1.5, taps=(-6, -6, -9, -9), lf=3, hf=2),
    P('Mono To Stereo', R1, 0, taps=(-12, -12, -12, -12), lf=6, hf=2),
    P('Haas Widener', FAT, 0, taps=(-6, INF, INF, INF)),
    P('Loudness Enhancer', FAT, 0, taps=(-9, -9, -9, -9), lf=2),
    P('Double Tracker Dark', CLD, 0, taps=(-9, -9, -9, -9), lf=4, hf=8),
    P('Thick Comb Double', C38, 0, taps=(-12, -12, -12, -12), lf=4, hf=2),
    P('Slap Double', SL1, 0, taps=(-12, -12, -12, -12)),
    P('Wall Of Sound', FAT, 5, taps=(-9, -9, -9, -9), lf=4, hf=3, inp=6),
    P('Tight Double L-R', FAT, 0, taps=(-9, -9, INF, INF)),
    P('Cluster Smear', CLD, 3, taps=(-9, -9, -9, -9), lf=4, hf=4),
]

BANK['Slapback & Short Echo'] = [
    P('Slap 1', SL1, 0, taps=(-6, -6, -6, -6)),
    P('Slap 2', SL2, 0, taps=(-6, -6, -6, -6)),
    P('Sun Studio Slap', SL1, 0, taps=(-9, -9, -12, -12), lf=5, hf=6, inp=6),
    P('Tape Slap', FAT, 1.5, taps=(-9, -9, -12, -12), lf=6, hf=6, echo=100),
    P('Wide Slap', SL2, 0, taps=(-9, -6, -6, -9), lf=4, hf=3),
    P('Slap Room', SL1, 3, taps=(-9, -9, -9, -9), lf=4, hf=3),
    P('Double Slap L-R', RP2, 0, taps=(-9, -9, -9, -9), lf=5, hf=3),
    P('Short Echo 80', FAT, 3, taps=(-9, -9, -12, -12), lf=5, hf=4, echo=80),
    P('Short Echo 60', FAT, 4, taps=(-9, -9, -12, -12), lf=5, hf=5, echo=60),
    P('Rockabilly Bounce', SL1, 4, taps=(-9, -9, -12, -12), lf=6, hf=5, echo=110),
    P('Slapback Dark', SL2, 0, taps=(-9, -9, -9, -9), lf=4, hf=9),
    P('Slapback Bright', SL1, 0, taps=(-9, -9, -9, -9), lf=6),
    P('Echo Program 250', ECH, 0, taps=(-6, -6, -6, -6)),
    P('Echo 250 Room', ECH, 3, taps=(-9, -9, -9, -9), lf=4, hf=3),
    P('Cluster Echo', ECH, 4, taps=(-9, -9, -9, -9), lf=5, hf=5, echo=250),
    P('Doubled Slap Pair', SL1, 0, taps=(-6, INF, INF, -6)),
    P('Slap Into Hall', SL2, 7, True, (-12, -12, -12, -12), lf=5, hf=4),
    P('Cloud Slap', CLD, 2, taps=(-9, -9, -9, -9), lf=5, hf=4),
]

BANK['Echo & Repeats'] = [
    P('Tape Echo 250', R1, 5, taps=(-9, -12, -12, -12), lf=4, hf=5, echo=250),
    P('Tape Echo Long Fade', R1, 7.5, taps=(-9, -12, -12, -12), lf=5, hf=6, echo=255),
    P('Echo 200', FAT, 5, taps=(-9, -9, -12, -12), lf=4, hf=4, echo=200),
    P('Echo 150', FAT, 5, taps=(-9, -9, -12, -12), lf=4, hf=4, echo=150),
    P('Sixteenths @120', FAT, 5.5, taps=(-9, -9, -12, -12), lf=4, hf=3, echo=125),
    P('Eighths @120', FAT, 5, taps=(-9, -9, -12, -12), lf=4, hf=4, echo=250),
    P('Sixteenths @128', FAT, 5.5, taps=(-9, -9, -12, -12), lf=4, hf=3, echo=117),
    P('Eighth Triplets @100', FAT, 5, taps=(-9, -9, -12, -12), lf=4, hf=4, echo=200),
    P('Sixteenths @90', FAT, 5.5, taps=(-9, -9, -12, -12), lf=4, hf=4, echo=167),
    P('Eighths @140', FAT, 5, taps=(-9, -9, -12, -12), lf=4, hf=4, echo=214),
    P('Sixteenths @100', FAT, 5.5, taps=(-9, -9, -12, -12), lf=4, hf=4, echo=150),
    P('Space Repeats 2', RP2, 0, taps=(-6, -6, -6, -6)),
    P('Space Repeats 3', RP3, 0, taps=(-6, -6, -6, -6)),
    P('Space Repeats 4', RP4, 0, taps=(-6, -6, -6, -6)),
    P('Repeat 4 Echo Bloom', RP4, 6, taps=(-9, -9, -9, -9), lf=4, hf=4, echo=255),
    P('Repeat 3 Echo', RP3, 5, taps=(-9, -9, -9, -9), lf=4, hf=4, echo=255),
    P('Ping Pong Repeats', RP2, 5, taps=(-9, -9, -9, -9), lf=4, hf=4, echo=255),
    P('Bouncing Ball', RP4, 3, taps=(-6, -9, -12, -15), lf=4, hf=3, echo=255),
    P('Echo Chamber', R3, 6, taps=(-12, -9, -9, -9), lf=4, hf=4, echo=180),
    P('Echo Hall', R4, 6, taps=(-12, -9, -9, -9), lf=4, hf=4, echo=255),
    P('Dark Repeats', R1, 7, taps=(-9, -12, -12, -12), lf=5, hf=9, echo=220),
    P('Endless Echo', R1, 9.5, taps=(-9, -12, -12, -12), lf=6, hf=7, echo=255),
    P('Ricochet Echo', RP3, 5, taps=(-9, -9, -9, -9), lf=4, hf=4, echo=125),
    P('Rhythm Taps', RP4, 2, taps=(-9, -9, -9, -9), lf=4, hf=3, echo=255),
]

# Resonators: echo mode at N ms with high feedback rings at 1000/N Hz and its harmonics
_res = []
for ms, fb in [(2, 8.6), (3, 8.6), (4, 8.8), (5, 8.8), (6, 8.8), (7, 9.0), (8, 9.0),
               (9, 9.0), (10, 9.2), (11, 9.2), (12, 9.2), (13, 9.3), (15, 9.4)]:
    _res.append(P(f'Resonator {note_name(1000.0 / ms)} ({ms} ms)', FAT, fb, taps=(-9, -12, -15, -18),
                  lf=3, hf=1, echo=ms))
BANK['Combs & Resonators'] = _res + [
    P('Comb 6', C6, 0, taps=(-6, -6, -6, -6)),
    P('Comb 10', C10, 0, taps=(-6, -6, -6, -6)),
    P('Comb 22', C22, 0, taps=(-6, -6, -6, -6)),
    P('Comb 38', C38, 0, taps=(-6, -6, -6, -6)),
    P('Comb Reverb 10', C10, 7, True, (-9, -9, -9, -9), lf=4, hf=2),
    P('Comb Reverb 22', C22, 6, False, (-9, -9, -9, -9), lf=4, hf=2),
    P('Metal Tube', C6, 8, taps=(-9, -9, -9, -9), lf=4, echo=6),
    P('Robot Voice', C10, 8.5, taps=(-9, -9, -9, -9), lf=5, echo=10),
    P('Harp Edge', C6, 0, taps=(-6, INF, INF, INF), lf=4),
]

BANK['Sci-Fi & FX'] = [
    P('Machine Room (J1)', R4, 10, True, (-9, -9, -9, -9), lf=3, modoff=True),
    P('Steel Drum Hall (J1)', R3, 9, True, (-9, -9, -9, -9), lf=4, hf=2, modoff=True),
    P('Metallic Room (J1)', R2, 9, False, (-9, -9, -9, -9), lf=3, hf=2, modoff=True),
    P('Station Hum (J1)', R1, 10, False, (-9, -9, -9, -9), lf=2, hf=3, modoff=True),
    P('Alien Transmission', C10, 9, taps=(-9, -9, -9, -9), lf=6, inp=6, echo=3),
    P('Tractor Beam', C22, 9.8, True, (-9, -9, -9, -9), lf=3),
    P('Starship Corridor', C38, 9, True, (-9, -9, -9, -9), lf=4, hf=2),
    P('Laser Echo', RP4, 9, taps=(-9, -9, -9, -9), lf=5, echo=2),
    P('Wormhole', CLD, 10, True, (-9, -9, -9, -9), lf=2, inp=7),
    P('Android', C6, 9, taps=(-9, -9, -12, -12), lf=5, hf=1, echo=6),
    P('Satellite Ping', RP4, 7, taps=(-6, -9, -9, -9), lf=8, echo=255),
    P('Frozen Moment', R4, 10, True, (-9, -9, -9, -9), lf=5, hf=5),
    P('Radio Ghost', C22, 8, taps=(-9, -9, -9, -9), lf=10, hf=9, inp=6.5, echo=230),
    P('Submarine', R2, 8, False, (-9, -9, -9, -9), lf=2, hf=10),
    P('Glass Comb', C6, 8, True, (-9, -9, -9, -9), lf=8),
    P('Spaceship Engine', R1, 9.5, taps=(-9, -9, -9, -9), hf=6, inp=6, echo=13),
    P('Time Tunnel', RP3, 9.5, True, (-9, -9, -9, -9), lf=4, hf=3),
    P('Black Hole', R4, 10, True, (-9, -9, -9, -9), hf=6, inp=7.5),
    P('Sonar', RP2, 7, taps=(-9, -9, -9, -9), lf=9, hf=6, echo=255),
    P('Pulsar', RP4, 8, taps=(-9, -9, -9, -9), lf=5, hf=2, echo=40),
    P('Ghost Choir (J1)', CLD, 9, True, (-9, -9, -9, -9), lf=5, hf=4, modoff=True),
    P('Hall Of Mirrors', RP4, 8, True, (-9, -9, -9, -9), lf=3, hf=1),
]

BANK['Dub & Lo-Fi'] = [
    P('Dub Siren Echo', R1, 9, taps=(-9, -12, -12, -12), lf=7, hf=8, inp=6.5, echo=255),
    P('Tubby Room', R2, 7, taps=(-9, -12, -12, -12), lf=6, hf=7, echo=220),
    P('Spring Of Dub', R1, 7.5, taps=(-9, -12, -12, -12), lf=6, hf=5, echo=30),
    P('Converter Grit', FAT, 0, taps=(-6, -9, -12, -12), lf=3, hf=4, inp=8.5),
    P('Crushed Room', R1, 5, taps=(-9, -9, -9, -12), lf=3, hf=2, inp=8),
    P('Cassette Echo', R1, 6, taps=(-9, -12, -12, -12), lf=8, hf=9, inp=6.5, echo=180),
    P('Dub Delay Throw', RP2, 8, taps=(-9, -9, -9, -9), lf=8, hf=7, echo=255),
    P('Basement Tape', R2, 6, taps=(-9, -9, -9, -12), lf=5, hf=9, inp=7),
    P('Dub Chord Stab', R1, 6.5, taps=(-9, -12, -12, -12), lf=8, hf=6, echo=250),
    P('Smeared Dub Hall', R4, 8, taps=(-9, -9, -9, -9), lf=7, hf=8, echo=255),
    P('Old Radio Room', C22, 4, taps=(-9, -9, -9, -9), lf=10, hf=10, inp=7),
    P('Bitter Echo', FAT, 7.5, taps=(-9, -9, -12, -12), lf=9, hf=4, inp=7.5, echo=160),
    P('Grunge Reverb', R3, 8, True, (-9, -9, -9, -9), lf=2, hf=2, inp=8),
    P('Dub Steppers', R1, 7, taps=(-9, -12, -12, -12), lf=8, hf=7, echo=188),
]

BANK['Mix Bus & Sends'] = [
    P('Mix Glue Room', R1, 2, taps=(-18, -18, -18, -18), lf=6, hf=4),
    P('Mix Depth', R2, 3, taps=(-18, -18, -15, -15), lf=6, hf=4),
    P('Subtle Air', R1, 1.5, taps=(-18, -18, -18, -18), lf=8),
    P('Mix Stereo Lift', FAT, 0, taps=(-18, -15, -15, -18), lf=7, hf=2),
    P('Mastering Ambience', R1, 1, taps=(-21, -21, -21, -21), lf=8, hf=3),
    P('Glue Fatty', FAT, 1, taps=(-18, -18, -18, -18), lf=6, hf=3),
    P('Send: Medium Room', R2, 5, taps=(-6, -6, -6, -6), lf=4, hf=3, direct=INF),
    P('Send: Long Hall', R4, 8, True, (-9, -6, -6, -6), lf=4, hf=3, direct=INF),
    P('Send: Eighths @120', FAT, 5, taps=(-6, -6, -9, -9), lf=5, hf=5, direct=INF, echo=250),
    P('Send: Fatty Double', FAT, 0, taps=(-6, -6, -6, -6), direct=INF),
    P('Send: Space Repeats', RP4, 2, taps=(-6, -6, -6, -6), lf=4, hf=3, direct=INF),
    P('Send: Bright Chamber', R3, 6.5, False, (-6, -6, -6, -6), lf=6, direct=INF),
]

BANK['Classic 1978'] = [
    P('Space Station', R2, 5, taps=(0, 0, 0, 0)),
    P('Rooms 1', R1, 4, taps=(-6, -6, -6, -6)),
    P('Rooms 4 Long', R4, 8, True, (-6, -6, -6, -6)),
    P('Comb-Auditioned Room', C22, 6, taps=(-6, -6, -6, -6)),
    P('Echo Ricochet x4', RP4, 7, taps=(-6, -6, -6, -6), hf=5, echo=255),
    P('Garage Grunge', R2, 7, True, (-6, -6, -6, -6), inp=7),
    P('Hole In The Middle', FAT, 3, taps=(-9, -9, -9, -9), lf=5, hf=3, direct=-3),
    P('Late Reverb Onset', R4, 8, True, (INF, INF, -6, -6)),
    P('Early Emphasis', R4, 6, True, (-3, -6, -12, -18)),
    P('Delayed Bloom', R3, 8, True, (INF, -12, -6, -3)),
    P('Fed-Back Comb Room', C10, 6, taps=(-6, -6, -6, -6), echo=10),
    P('Nightclub Ambience', R2, 5, taps=(-9, -9, -9, -9), lf=4, hf=2),
    P('Rear Channel Ambience', R3, 4, taps=(-9, -9, -9, -9), lf=4, hf=3, direct=INF),
    P('Feldon Classic', R3, 7, True, (-6, -6, -6, -6), lf=2, hf=2),
    P('Broadcast Sweetener', R1, 2.5, taps=(-12, -12, -12, -12), lf=6, hf=3),
    P('Full Throttle', R4, 10, True, (0, 0, 0, 0), inp=6),
]

# Mix-ready wet levels: instrument and space categories sit a little lower for insert use
CATEGORY_TAP_TRIM = {'Rooms & Ambience': -2, 'Halls & Large Spaces': -2, 'Vocals': -3,
                     'Drums & Percussion': -3, 'Guitar': -3, 'Keys & Synths': -3, 'Bass': -2}

# ---- convert designs written on the v2 knob laws to the real SST-282 pot laws (v3 engine) ----
def loaded(x, rl, rp=50e3):
    if x <= 0: return 0.0
    rb = x * rp; rt = (1 - x) * rp; par = rb * rl / (rb + rl); return par / (rt + par)
def inv_loaded(g, rl):
    lo, hi = 0.0, 1.0
    for _ in range(60):
        m = 0.5 * (lo + hi)
        (lo, hi) = (m, hi) if loaded(m, rl) < g else (lo, m)
    return 0.5 * (lo + hi)
def fb_v3(fb_old, echo_mode):
    k = fb_old / 10.0
    if echo_mode:   # v2: G = k^0.8 (max 1.0); v3: 0.883 * loaded(x, 53.2k)
        return round(10 * inv_loaded(min(1.0, k ** 0.8), 53.2e3), 2)
    return round(10 * inv_loaded(k ** 0.6, 12.4e3), 2)   # v2: G = Gmax * k^0.6
def inp_v3(inp_old):
    g = 4 * (inp_old / 10) ** 2                               # v2 law (5 = unity)
    ref = loaded(0.5, 37e3)
    return round(10 * inv_loaded(min(1.0, g * ref), 37e3), 2)

def flatten():
    out = []
    for cat, items in BANK.items():
        t = CATEGORY_TAP_TRIM.get(cat, 0)
        for p in items:
            d = dict(p); d['category'] = cat
            if p['direct'] is not None:   # send presets keep full wet level
                d['taps'] = tuple(None if v is None else v + t for v in p['taps'])
            d['fb'] = fb_v3(p['fb'], p['echo'] is not None) if p['fb'] > 0 else 0.0
            d['inp'] = inp_v3(p['inp'])
            out.append(d)
    return out

if __name__ == '__main__':
    allp = flatten()
    names = [p['name'] for p in allp]
    dup = {n for n in names if names.count(n) > 1}
    print('presets:', len(allp), 'categories:', len(BANK), 'duplicates:', dup or 'none')
    for c, v in BANK.items(): print(f'  {c:24} {len(v)}')
    json.dump(allp, open(os.path.join(os.path.dirname(__file__), 'presets_design.json'), 'w'), indent=1)
