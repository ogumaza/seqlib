// SPDX-License-Identifier: MIT

// The opcodes of an SFZ region that come from numbers alone: its tuning, its volume, its amplitude envelope, its
// velocity curve and its loop. Each function returns its opcodes with a space before each one. They're appended to the
// line of a region. kEnvelopeFallDb gives the fall of the decay and the release of an amplitude envelope.

#pragma once

#include <cstdint>
#include <numbers>
#include <span>
#include <string>

namespace seqlib::sfz
{

// The decibels that the decay and the release of an amplitude envelope fall over ampeg_decay and ampeg_release: a
// factor of e^-8, or 8 × 20 / ln 10 dB (69.49 dB). sfzformat.com's page on ampeg_attack gives that curve.
inline constexpr double kEnvelopeFallDb = 8.0 * 20.0 / std::numbers::ln10;

// The opcodes that tune a region by `cents`: transpose for the whole semitones and tune for the cents left over. Each
// is written only if it isn't 0.
std::string TuneOpcodes(int cents);

// The volume opcode of a region `db` decibels above its sample, with 2 fractional digits. A volume that rounds to 0, or
// NaN, returns an empty string.
std::string VolumeOpcode(double db);

// An amplitude envelope in SFZ units: its times in seconds, and its sustain level in percent.
struct AmpEnvelope
{
    double delay = 0.0;
    double attack = 0.0;
    double hold = 0.0;
    double decay = 0.0;
    double sustain = 100.0;
    double release = 0.0;
};

// The ampeg opcodes of `e`, with at most 6 fractional digits. ampeg_delay, ampeg_attack and ampeg_hold are written
// above 0. ampeg_decay and ampeg_sustain are written together below a sustain of 100. ampeg_release is always written.
std::string AmpEnvelopeOpcodes(const AmpEnvelope& e);

// A point of a region's velocity curve: a velocity from 1 to 127, and the region's gain there in amplitude.
struct VelocityPoint
{
    int velocity = 127;
    double gain = 1.0;
};

// The amp_velcurve_N opcodes of `points`, in their order, with the gains at 6 fractional digits. sfzformat.com's page
// on amp_velcurve_N gives the curve from 0 at velocity 0 to 1 at velocity 127, with straight lines between the points.
std::string AmpVelcurveOpcodes(std::span<const VelocityPoint> points);

// The loop opcodes: a continuous loop from sample `start` to sample `end`, the last sample in the loop, or no loop.
std::string LoopOpcodes(bool loop, uint32_t start, uint32_t end);

} // namespace seqlib::sfz
