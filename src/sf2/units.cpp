// SPDX-License-Identifier: MIT

// Conversions to SoundFont 2 units (see units.h).

#include "seqlib/sf2/units.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace seqlib::sf2
{
namespace
{

// Synthesizers that apply 0.4 of the initialAttenuation generator play its value divided by this (see
// ToZoneAttenuation).
constexpr double kGeneratorScale = 2.5;

} // namespace

int ToTimecents(double ms, int lo, int hi)
{
    if (ms <= 1.0)
    {
        return lo;
    }

    return std::clamp(ToTimecents(ms), lo, hi);
}

int ToTimecents(double ms)
{
    return static_cast<int>(std::lround(1200.0 * std::log2(ms / 1000.0)));
}

int AbsoluteCents(double hz)
{
    return static_cast<int>(std::lround(1200.0 * std::log2(hz / 8.176)));
}

int LfoFrequency(double hz)
{
    return std::clamp(AbsoluteCents(hz), -16000, 4500);
}

int SustainCentibels(double sustain_db)
{
    // NaN, and a level at the peak or above it, give 0. lround of NaN differs between platforms.
    const double centibels = -10.0 * sustain_db;
    if (!(centibels > 0.0))
    {
        return 0;
    }

    // A clamp before the rounding keeps lround in range for any level. -inf gives silence.
    return static_cast<int>(std::lround(std::min<double>(centibels, kMaxCentibels)));
}

int16_t ToAmount(double value)
{
    return static_cast<int16_t>(std::clamp(std::lround(value), -32768L, 32767L));
}

double SoundFontPan(double p)
{
    p = std::clamp(p, -1.0, 1.0);
    if (p >= 1.0)
    {
        return 1.0;
    }

    return 4.0 / std::numbers::pi * std::atan(std::sqrt((1.0 + p) / (1.0 - p))) - 1.0;
}

ZoneAttenuation ToZoneAttenuation(double centibels)
{
    // NaN, and an attenuation of 0 or less, give none.
    if (!(centibels > 0.0))
    {
        return {};
    }

    const double clamped = std::min<double>(centibels, kMaxCentibels);
    ZoneAttenuation result;
    result.generator = static_cast<int>(std::lround(std::min<double>(clamped * kGeneratorScale, kMaxCentibels)));

    // The modulator contains what the generator leaves. Up to 576 cB, that's at most 0.2 cB. It rounds to none.
    const auto rest = static_cast<int16_t>(std::lround(clamped - result.generator / kGeneratorScale));
    if (rest > 0)
    {
        result.modulator = Modulator{kNoController, kInitialAttenuation, rest, kNoController, kLinear};
    }

    return result;
}

ZonePan ToZonePan(int pan)
{
    ZonePan result;
    result.generator = std::clamp(pan, -kMaxPan, kMaxPan);

    // The modulator contains what the generator leaves.
    const int rest = pan - result.generator;
    if (rest != 0)
    {
        result.modulator = Modulator{kNoController, kPan, ToAmount(rest), kNoController, kLinear};
    }

    return result;
}

double Cc10Position(int value)
{
    return (value - 64) / 64.0;
}

} // namespace seqlib::sf2
