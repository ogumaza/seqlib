// SPDX-License-Identifier: MIT

// The reverb time of General MIDI 2 (see reverb.h).

#include "seqlib/midi/reverb.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>

#include "midi/values.h"
#include "seqlib/midi/encoder.h"

namespace seqlib::midi
{
namespace
{

// The parameters of the reverb in a Global Parameter Control message.
constexpr uint8_t kTypeParameter = 0;
constexpr uint8_t kTimeParameter = 1;

// The Global Parameter Control message that sets parameter `parameter` of the reverb to `value`.
std::vector<uint8_t> ReverbParameter(uint8_t parameter, uint8_t value)
{
    constexpr uint8_t kDeviceControl = 0x04;
    constexpr uint8_t kGlobalParameterControl = 0x05;
    constexpr uint8_t kSlotPathLength = 1; // pairs of bytes
    constexpr uint8_t kParameterSize = 1;  // bytes
    constexpr uint8_t kValueSize = 1;
    constexpr uint8_t kReverbSlotMsb = 1; // the effect 01 01
    constexpr uint8_t kReverbSlotLsb = 1;

    return UniversalRealTime(
        kDeviceControl, kGlobalParameterControl,
        {kSlotPathLength, kParameterSize, kValueSize, kReverbSlotMsb, kReverbSlotLsb, parameter, value});
}

// The value of a Reverb Time message for `seconds`, before it's rounded and limited: ln(seconds) / 0.025 + 40.
double ExactValue(double seconds)
{
    return seconds > 0 ? 40.0 + 40.0 * std::log(seconds) : -std::numeric_limits<double>::infinity();
}

// The value of Reverb Time at tick `tick`: that of the last of `times` before it, or with `at_tick` at it too. `times`
// isn't empty. Its first time counts as a time at tick 0.
uint8_t ValueAt(std::span<const Performance::ReverbTime> times, uint32_t tick, bool at_tick)
{
    uint8_t value = ReverbTimeValue(times.front().seconds);
    for (const Performance::ReverbTime& time : times.subspan(1))
    {
        if (time.tick < tick || (at_tick && time.tick == tick))
        {
            value = ReverbTimeValue(time.seconds);
        }
    }

    return value;
}

// Runs a band-pass of one octave around 250 Hz over `samples`: the biquad of the Audio EQ Cookbook with a gain of 1 at
// the centre.
void PassLowRange(std::vector<double>& samples, double sample_rate)
{
    constexpr double kCentreHz = 250.0;
    constexpr double kOctaves = 1.0;

    const double w0 = 2.0 * std::numbers::pi * kCentreHz / sample_rate;
    const double alpha = std::sin(w0) * std::sinh(std::numbers::ln2 / 2.0 * kOctaves * w0 / std::sin(w0));
    const double b0 = alpha / (1.0 + alpha);
    const double a1 = -2.0 * std::cos(w0) / (1.0 + alpha);
    const double a2 = (1.0 - alpha) / (1.0 + alpha);

    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    for (double& sample : samples)
    {
        const double y = b0 * (sample - x2) - a1 * y1 - a2 * y2;
        x2 = x1;
        x1 = sample;
        y2 = y1;
        y1 = y;
        sample = y;
    }
}

} // namespace

uint8_t ReverbTimeValue(double seconds)
{
    return static_cast<uint8_t>(std::lround(std::clamp(ExactValue(seconds), 0.0, double{detail::kMaxDataByte})));
}

bool ReverbTimeFits(double seconds)
{
    const double value = ExactValue(seconds);

    return value >= -0.5 && value < detail::kMaxDataByte + 0.5;
}

std::vector<uint8_t> ReverbTypeMessage(uint8_t type)
{
    return ReverbParameter(kTypeParameter, type);
}

std::vector<uint8_t> ReverbTimeMessage(double seconds)
{
    return ReverbParameter(kTimeParameter, ReverbTimeValue(seconds));
}

std::vector<ReverbMessage> ReverbMessages(std::span<const Performance::ReverbTime> times,
                                          const std::optional<Performance::Loop>& loop)
{
    std::vector<ReverbMessage> messages;
    if (times.empty())
    {
        return messages;
    }

    uint8_t value = ReverbTimeValue(times.front().seconds);
    messages.push_back({.bytes = ReverbTypeMessage(kLargeHall)});
    messages.push_back({.bytes = ReverbTimeMessage(times.front().seconds)});
    for (const Performance::ReverbTime& time : times.subspan(1))
    {
        if (ReverbTimeValue(time.seconds) != value)
        {
            value = ReverbTimeValue(time.seconds);
            messages.push_back({.tick = time.tick, .bytes = ReverbTimeMessage(time.seconds)});
        }
    }

    if (!MarksLoop(loop))
    {
        return messages;
    }

    const uint8_t at_start = ValueAt(times, loop->start, true);
    if (ValueAt(times, loop->end, false) != at_start || ValueAt(times, loop->end, true) != at_start)
    {
        const auto later = std::ranges::find_if(messages, [&](const ReverbMessage& m) { return m.tick > loop->start; });
        messages.insert(later, {loop->start, ReverbParameter(kTimeParameter, at_start), true});
    }

    return messages;
}

std::optional<double> MeasureReverbTime(std::span<const std::vector<double>> channels, double sample_rate)
{
    std::vector<double> energy(channels.empty() ? 0 : channels.front().size(), 0.0);
    for (const std::vector<double>& channel : channels)
    {
        if (channel.size() != energy.size())
        {
            return std::nullopt;
        }

        std::vector<double> low = channel;
        PassLowRange(low, sample_rate);
        PassLowRange(low, sample_rate);

        for (std::size_t i = 0; i < low.size(); i++)
        {
            energy[i] += low[i] * low[i];
        }
    }

    return EnergyDecayTime(energy, sample_rate);
}

std::optional<double> EnergyDecayTime(std::span<const double> energy, double sample_rate)
{
    constexpr double kTopDb = -5.0;
    constexpr double kBottomDb = -35.0;
    constexpr double kFallDb = 60.0;
    constexpr double kLeastSpanDb = 1.0;  // a range of levels without a decay spans less
    constexpr double kTailDb = -55.0;     // a share of the energy in the last samples that is no clean end
    constexpr std::size_t kTailPart = 10; // the last tenth of the samples

    // The energy that is left from each sample on.
    std::vector<double> left(energy.begin(), energy.end());
    for (std::size_t i = left.size(); i-- > 1;)
    {
        left[i - 1] += left[i];
    }

    if (!left.empty() && !std::isfinite(left[0]))
    {
        return std::nullopt;
    }

    // A response that stops before it dies away, or that has a floor, keeps too much energy in its last tenth.
    const std::size_t tail = left.size() - left.size() / kTailPart;
    if (tail < left.size() && left[0] > 0 && left[tail] >= left[0] * std::pow(10.0, kTailDb / 10.0))
    {
        return std::nullopt;
    }

    // The sums of the line through the curve, from the first sample of the range: the time in samples, and the fall in
    // decibels. The curve never rises. The range is therefore a run of samples.
    double first_db = 0, last_db = 0;
    double count = 0, sum_x = 0, sum_y = 0, sum_yy = 0, sum_xy = 0;
    for (std::size_t i = 0; i < left.size() && left[i] > 0; i++)
    {
        const double db = 10.0 * std::log10(left[i] / left[0]);
        if (db < kBottomDb)
        {
            break;
        }
        if (db > kTopDb)
        {
            continue;
        }

        if (count == 0)
        {
            first_db = db;
        }
        last_db = db;

        const double x = count;
        const double y = db - first_db;
        count += 1;
        sum_x += x;
        sum_y += y;
        sum_yy += y * y;
        sum_xy += x * y;
    }

    if (first_db - last_db < kLeastSpanDb)
    {
        return 0.0;
    }

    // The line of the time against the level. Its slope in decibels a sample is the variance of the level over the
    // covariance. The covariance is negative, because the curve falls.
    const double covariance = count * sum_xy - sum_x * sum_y;
    const double slope = (count * sum_yy - sum_y * sum_y) / covariance;

    return kFallDb / -slope / sample_rate;
}

} // namespace seqlib::midi
