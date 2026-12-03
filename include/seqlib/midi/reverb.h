// SPDX-License-Identifier: MIT

// The reverb time of General MIDI 2: its messages (Global Parameter Control), the messages of a performance, and the
// reverb time of an effect, measured on its response to an impulse.

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "seqlib/midi/performance.h"

namespace seqlib::midi
{

// The reverb type Large Hall, the default of General MIDI 2.
inline constexpr uint8_t kLargeHall = 4;

// Returns the value of a Reverb Time message for a reverb time of `seconds`: 40 + 40 ln(seconds), rounded to the
// nearest and limited to 0 to 127. The values 0 to 127 play 0.37 s to 8.8 s, each 2.5 % longer than the one before. A
// time of 0 or less, or NaN, gives 0.
uint8_t ReverbTimeValue(double seconds);

// Returns true if a Reverb Time message can store `seconds` to the nearest value. ReverbTimeValue() gives any other
// time the nearer end of its range.
bool ReverbTimeFits(double seconds);

// Returns the Reverb Type message for `type`. Throws std::invalid_argument for a type above 127. A player then sets the
// reverb time to the default of the type. A player can also silence the reverb that sounds.
std::vector<uint8_t> ReverbTypeMessage(uint8_t type);

// Returns the Reverb Time message for `seconds` (ReverbTimeValue).
std::vector<uint8_t> ReverbTimeMessage(double seconds);

// A reverb message of a performance: the tick, and the bytes from F0 to F7.
struct ReverbMessage
{
    uint32_t tick = 0;
    std::vector<uint8_t> bytes;

    // Whether the message goes after the marker of the loop start at that tick. Any other message at the tick goes
    // before the marker.
    bool after_loop_start = false;
};

// Returns the messages that set the reverb times `times`. The times are in order of tick. The first time counts as a
// time at tick 0: Reverb Type (kLargeHall) and that time go there. Reverb Time comes again at the tick of each later
// time whose value differs from the value in force (ReverbTimeValue). Returns none if `times` is empty.
//
// A player that jumps from the end of `loop` to the start keeps the reverb time. If the loop ends with another value
// than it starts with, the start time comes again at the start, after the marker. A time before the last tick of the
// loop counts as the end, and so does a time on it: a player may jump before it reads the events of the tick. A loop
// that doesn't end after it starts counts as none.
std::vector<ReverbMessage> ReverbMessages(std::span<const Performance::ReverbTime> times,
                                          const std::optional<Performance::Loop>& loop);

// Returns the reverb time in seconds of an effect, as General MIDI 2 defines it: the time in which the low range falls
// by 60 dB. `channels` contains the samples of each channel of the response to an impulse, without the direct sound, at
// `sample_rate` samples a second. The rate is 2 kHz or more. The low range is the octave around 250 Hz: two passes of a
// band-pass over each channel. EnergyDecayTime() measures the sum of the squares of the channels. The results are:
// - No value: EnergyDecayTime() gives none, or the channels have different lengths.
// - 0: silence only.
// - A time otherwise. A single echo gives the ring of the band-pass, a few hundredths of a second. Echoes over about
//   17.5 dB apart, and several taps without feedback, give a rough time that grows with their spacing, or the ring.
//   Such a time doesn't describe a decay.
//
// The caller supplies at least about one reverb time of samples, with a floor about 60 dB or more under the start of
// the response. An integer model of an effect requires a large impulse for that. A response of separate echoes contains
// ten or more of them. With fewer, a cut between two echoes can go unseen. A response that is cut and then filled with
// zeros gives a wrong time. Fill a channel with zeros only after it has died away.
std::optional<double> MeasureReverbTime(std::span<const std::vector<double>> channels, double sample_rate);

// Measures the time in seconds in which a decay falls by 60 dB. `energy` is the energy sample by sample, ten samples or
// more. The results are:
// - No value: the total energy isn't finite, or the last tenth of the samples contains -55 dB or more of it. A decay
//   with such an end is cut off before it has died away, or has a floor. A time from it would be wrong.
// - 0: the energy ends cleanly, and the levels of the curve from -5 to -35 dB span under 1 dB. Examples are silence and
//   a single echo. Energy with exact steps is another, where the echoes are over 17.5 dB apart.
// - A time otherwise. It comes from the Schroeder curve (the energy that is left, in decibels) from -5 to -35 dB: the
//   least-squares line of the time against the level. The curve of equal echoes is a staircase, and that line has the
//   slope of its repeats.
std::optional<double> EnergyDecayTime(std::span<const double> energy, double sample_rate);

} // namespace seqlib::midi
