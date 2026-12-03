// SPDX-License-Identifier: MIT

// The fit of a fall in volume to the decay or the release of a SoundFont 2 or SFZ envelope. Those stages fall in a
// straight line of decibels. A fall in a straight line of amplitude to silence gets a stage with the energy of the
// fall: the integral over time of the squared amplitude. A note that plays the stage then has the loudness of a note
// that plays the fall. A fall of another shape gets a stage that follows its first decibels.

#pragma once

#include <numbers>
#include <span>

namespace seqlib
{

// A point of a fall: its time and its amplitude.
struct FallPoint
{
    double time = 0.0;
    double amplitude = 0.0;
};

// The rate in decibels per unit of time of a fall in a straight line of decibels whose energy is `energy`. The energy
// is in the same unit of time and relative to the squared amplitude at the start of the fall. A fall at r decibels per
// unit has an energy of 10 / (r ln 10). The rate is therefore 10 / (energy ln 10). An energy of 0 or less gives
// infinity: the stage ends at once.
double FallRateOfEnergy(double energy);

// The energy of a fall in straight lines of amplitude between `points`, in rising time, relative to the squared
// amplitude of the first point. Each line contributes (t1 - t0) (a0^2 + a0 a1 + a1^2) / 3. Fewer than two points, or a
// first amplitude of 0 or less, give 0.
double LinesEnergy(std::span<const FallPoint> points);

// The energy of a fall sampled every `step` units of time, relative to the squared amplitude of `levels[0]`, the
// start. Each later level counts for one step. Fewer than two levels, or a first level of 0 or less, give 0.
double SampledEnergy(std::span<const float> levels, double step);

// The decibels that a fall with the energy of a straight line of amplitude to silence falls in the time of the line:
// 30 / ln 10, about 13.0 dB. The line falls as 1 - t / T, with an energy of T / 3.
inline constexpr double kLineFallDb = 30.0 / std::numbers::ln10;

// The rate in decibels per unit of time of a fall by the energy of a straight line of amplitude from its start to
// silence in `time` units: kLineFallDb / time. A time of 0 or less gives infinity.
double LineFallRate(double time);

// The rate in decibels per unit of time of a fall that reaches 14 dB under its start when a straight line of amplitude
// to silence in `time` units does: 14 / ((1 - 10^(-14/20)) time), about 17.49 / time. It is CrossingRate at 14 dB for
// the line. A time of 0 or less gives infinity.
double LineCrossingRate(double time);

// A fall in an envelope: a hold at the start of the fall, then a straight line of decibels at `rate` decibels per unit
// of time. An infinite rate ends the stage at once.
struct HeldFall
{
    double hold = 0.0;
    double rate = 0.0;
};

// The amplitude at `time` of straight lines of amplitude between `points`, in rising time. It is the last amplitude
// after the last point, and 0 without points.
double FallAmplitude(std::span<const FallPoint> points, double time);

// Whether the fall in lines between `points`, from the first, is a straight line of amplitude to silence. The amplitude
// at each point up to the first silent one then lies within 3 % of the first amplitude of the line between those two.
// Silence is 80 dB under the first amplitude. Without a silent point, the last point ends the line.
bool IsLineToSilence(std::span<const FallPoint> points);

// The hold and the rate that come closest to the fall in lines between `points`, from the first, by least squares in
// decibels. The fit covers the fall to 20 dB under its start, or to its last amplitude if that is higher. It covers at
// least `shortest` units of time. A fall of no time has no hold and an infinite rate.
HeldFall FitHeldFall(std::span<const FallPoint> points, double shortest = 0.0);

// The fit of a decay to silence, sampled every `step` units of time from its start. A straight line of amplitude
// (IsLineToSilence) gets its energy and no hold. Another fall gets FitHeldFall.
HeldFall FitDecayToSilence(std::span<const float> levels, double step);

// The rate of a release to silence, sampled every `step` units of time from its start. A straight line of amplitude
// (IsLineToSilence) gets its energy. Another fall gets the rate that reaches 14 dB under the start when the fall does.
double FitReleaseToSilence(std::span<const float> levels, double step);

// The rate of a fall that reaches `db` decibels under the amplitude `start` when `levels` do. The levels are sampled
// every `step` units of time, and the time is interpolated in decibels. A fall that never reaches that level, or that
// reaches it at once, gives infinity.
double CrossingRate(std::span<const float> levels, double step, double start, double db);

} // namespace seqlib
