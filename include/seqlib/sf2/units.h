// SPDX-License-Identifier: MIT

// Conversions to SoundFont 2 units, the ranges of the envelope generators and the fall of a volume envelope.

#pragma once

#include <cstdint>
#include <optional>

#include "seqlib/sf2/soundfont.h"

namespace seqlib::sf2
{

// The decibels that the decay and the release of a volume envelope fall over the times of decayVolEnv and
// releaseVolEnv. A decay to a sustain of 100 dB takes the whole time.
inline constexpr double kEnvelopeFallDb = 100.0;

// The ranges of the envelope and LFO generators in timecents (SoundFont 2.01, section 8.1.3): every time from 1 ms,
// attacks, decays and releases up to 8000, and delays and holds up to 5000. Pass them to ToTimecents as `lo` and `hi`.
inline constexpr int kShortestTimecents = -12000;
inline constexpr int kLongestTimecents = 8000;
inline constexpr int kLongestHoldTimecents = 5000;

// The largest sustainVolEnv and initialAttenuation in centibels (section 8.1.3): 144 dB.
inline constexpr int kMaxCentibels = 1440;

// Converts `ms` milliseconds to timecents, rounded to the nearest and clamped to `lo`..`hi`. A time of 1 ms or less
// returns `lo`.
int ToTimecents(double ms, int lo, int hi);

// Converts `ms` milliseconds to timecents, rounded to the nearest, with no limits. `ms` must be positive.
int ToTimecents(double ms);

// Converts a frequency of `hz` hertz to absolute cents, 1200 log2(hz / 8.176), rounded to the nearest, with no limits.
// `hz` must be positive and finite.
int AbsoluteCents(double hz);

// Converts an LFO frequency of `hz` hertz to the absolute cents of freqModLFO and freqVibLFO, 1200 log2(hz / 8.176),
// rounded to the nearest and clamped to the generator range -16000..4500 (SoundFont 2.01, sections 8.1.2 and 8.1.3).
// `hz` must be positive and finite.
int LfoFrequency(double hz);

// Converts a sustain level of `sustain_db` decibels from an envelope's peak to sustainVolEnv: centibels of attenuation,
// clamped to the generator range 0..kMaxCentibels and then rounded to the nearest. A level above the peak gives 0, and
// one of -inf gives kMaxCentibels. NaN gives 0.
int SustainCentibels(double sustain_db);

// Converts `value` to the signed 16-bit amount of a generator or a modulator: rounded to the nearest and clamped to
// -32768..32767. `value` must not be NaN.
int16_t ToAmount(double value);

// Converts pan `p` under a square-root pan law to the pan that gives the same left/right ratio under the sin/cos pan
// law of SoundFont. Both run from -1 (left) to 1 (right). A pan outside that range is clamped to it.
//
// The square-root law is left = sqrt((1 - p) / 2), right = sqrt((1 + p) / 2). FluidSynth and the SoundFont 2 reference
// implementation use a sin/cos law: right = sin((p' + 1) * pi / 4). Both preserve power. Matching their left/right
// ratios therefore also matches their gains:
//
// p' = 4 / pi * atan(sqrt((1 + p) / (1 - p))) - 1
double SoundFontPan(double p);

// An attenuation in the form that a zone stores it (ToZoneAttenuation).
struct ZoneAttenuation
{
    int generator = 0;                  // the initialAttenuation value in centibels, 0 to 1440. A zone leaves 0 out
    std::optional<Modulator> modulator; // the attenuation beyond the range of the generator, if there is any
};

// Converts an attenuation of `centibels` into the value of the initialAttenuation generator and a modulator for the
// rest. The SoundFont 2.04 specification attenuates a note by the value of the generator (section 8.1.2, generator 48).
// The range of the generator is 0 to 1440 cB (section 8.1.3). The E-mu chips of Creative's Sound Blaster cards,
// FluidSynth, BASSMIDI and most other SoundFont synthesizers apply 0.4 of the value. The generator therefore contains
// 2.5 times the attenuation, rounded to the nearest centibel. Those synthesizers then play the attenuation to within
// 0.2 cB. Rounding the attenuation before the product would add up to 0.5 cB more.
//
// Those synthesizers play the generator limit of 1440 cB as 576 cB. A modulator contains any attenuation beyond that,
// rounded to the nearest centibel. Its source and its amount source are No Controller. Section 8.2.1 counts No
// Controller as 1. The transform of the modulator is linear. Its amount adds to the value of the generator (sections
// 7.8 and 9.5.1). From version 2.4.5, FluidSynth applies all of the amount of the modulator. BASSMIDI and earlier
// versions of FluidSynth ignore the modulator. They play the zone at 576 cB.
//
// A synthesizer that follows the specification plays each attenuated zone more quietly than these synthesizers do: at
// 2.5 times the attenuation, and at 144 dB or more from 576 cB up. `centibels` is clamped to 0 to 1440. NaN means no
// attenuation.
ZoneAttenuation ToZoneAttenuation(double centibels);

// The range of the pan generator in 0.1 % of a full pan (section 8.1.3): -500 for full left to 500 for full right.
inline constexpr int kMaxPan = 500;

// A pan in the form that a zone stores it (ToZonePan).
struct ZonePan
{
    int generator = 0;                  // the pan generator's value, -kMaxPan to kMaxPan. A zone leaves 0 out
    std::optional<Modulator> modulator; // the pan beyond the range of the generator, if there is any
};

// Converts a zone's pan of `pan`, in 0.1 % of a full pan, into the value of the pan generator and a modulator for the
// rest. The generator contains the pan up to its range of -500 to 500 (section 8.1.3). A modulator contains the rest.
// Its source and its amount source are No Controller. Section 8.2.1 counts that source as 1. Its transform is linear.
// Its amount adds to the value of the generator (sections 7.8 and 9.5.1).
//
// A synthesizer adds the generator and every modulator of the pan, CC10's (kCc10ToPan) among them, and plays the sum
// within the generator's range. A zone whose pan passes the range still moves the sum by all of its pan. With CC10 at
// full left, a zone at 700 plays 20 % right of the centre, where a zone at 500 plays at the centre. BASSMIDI and
// versions of FluidSynth before 2.4.5 ignore the modulator. They play the zone at the generator's value. The rest is
// clamped to a modulator's amount, -32768 to 32767.
ZonePan ToZonePan(int pan);

// The position, from -1 for full left to 63/64 for full right, at which kCc10ToPan places CC10's value `value`:
// (value - 64) / 64. The modulator's source is bipolar and linear, and its amount of 500 is half of a full pan.
double Cc10Position(int value);

} // namespace seqlib::sf2
