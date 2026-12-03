// SPDX-License-Identifier: MIT

// Tests for seqlib/envelope_fall.h. The expected values are closed forms: the energy of a straight line of amplitude,
// (1 - t / T)^2 integrated over T, which is T / 3, the energy of a fall at r dB per unit, 10 / (r ln 10), and the hold,
// the rate and the crossings of falls made from them.

#include "seqlib/envelope_fall.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <vector>

#include "test.h"

namespace
{

using seqlib::FallPoint;
using seqlib::testing::Check;

bool Near(double a, double b, double tolerance)
{
    return std::abs(a - b) <= tolerance * std::max(std::abs(b), 1.0);
}

// The amplitude of a straight line from 1 at 0 to 0 at `time`, sampled every `step`, to its end.
std::vector<float> SampledLine(double time, double step)
{
    std::vector<float> levels;
    for (std::size_t i = 0; static_cast<double>(i) * step <= time; i++)
    {
        levels.push_back(static_cast<float>(1.0 - static_cast<double>(i) * step / time));
    }

    return levels;
}

// A hold of `hold` units and then a fall of `rate` dB a unit to `depth` dB under 1, in points every 1 / 1000 of a unit.
std::vector<FallPoint> HeldPoints(double hold, double rate, double depth)
{
    std::vector<FallPoint> points;
    const int count = static_cast<int>(std::lround((hold + depth / rate) * 1000.0));
    for (int i = 0; i <= count; i++)
    {
        const double time = i / 1000.0;
        points.push_back({time, std::pow(10.0, -rate * std::max(time - hold, 0.0) / 20.0)});
    }

    return points;
}

// The amplitudes of `points`.
std::vector<float> LevelsOf(const std::vector<FallPoint>& points)
{
    std::vector<float> levels;
    for (const FallPoint& p : points)
    {
        levels.push_back(static_cast<float>(p.amplitude));
    }

    return levels;
}

} // namespace

SEQLIB_TEST(envelope_fall, RateOfEnergy)
{
    const double kLn10 = std::numbers::ln10;

    Check(Near(seqlib::FallRateOfEnergy(1.0), 10.0 / kLn10, 1e-15), "an energy of 1 falls 10 / ln 10 dB a unit");
    Check(Near(seqlib::FallRateOfEnergy(0.25), 40.0 / kLn10, 1e-15), "a quarter of it falls four times as fast");
    Check(std::isinf(seqlib::FallRateOfEnergy(0.0)), "no energy ends at once");
    Check(std::isinf(seqlib::FallRateOfEnergy(-1.0)), "so does a negative energy");
}

SEQLIB_TEST(envelope_fall, LineToSilence)
{
    const double kLn10 = std::numbers::ln10;

    Check(Near(seqlib::LineFallRate(1.0), 30.0 / kLn10, 1e-15), "a line over 1 unit falls 30 / ln 10 dB a unit");
    Check(Near(seqlib::LineFallRate(2.0), 15.0 / kLn10, 1e-15), "a line twice as long falls half as fast");
    Check(Near(seqlib::LineFallRate(0.6) * 0.6, 13.028834457097554, 1e-15), "13.0 dB in the time of any line");
    Check(std::isinf(seqlib::LineFallRate(0.0)), "a line of no time ends at once");
    Check(Near(seqlib::kLineFallDb, 10.0 * std::log10(std::exp(3.0)), 1e-15), "the line falls 10 log10(e^3) dB");
    Check(Near(seqlib::LineFallRate(3.0), seqlib::FallRateOfEnergy(1.0), 1e-15),
          "a line of 3 units has an energy of 1");
}

SEQLIB_TEST(envelope_fall, Lines)
{
    const std::vector<FallPoint> line = {{0.0, 0.5}, {2.0, 0.0}};
    const std::vector<FallPoint> held = {{1.0, 0.8}, {1.5, 0.8}, {2.5, 0.0}};
    const std::vector<FallPoint> halves = {{0.0, 1.0}, {1.0, 0.5}, {2.0, 0.0}};

    Check(Near(seqlib::LinesEnergy(line), 2.0 / 3.0, 1e-15), "a line from any level has T / 3 relative to its start");
    Check(Near(seqlib::LinesEnergy(held), 0.5 + 1.0 / 3.0, 1e-15), "a hold adds its time");
    Check(Near(seqlib::LinesEnergy(halves), (1.0 + 0.5 + 0.25) / 3.0 + 0.25 / 3.0, 1e-15),
          "each line adds (t1 - t0) (a0^2 + a0 a1 + a1^2) / 3");
    Check(Near(seqlib::FallRateOfEnergy(seqlib::LinesEnergy(line)), seqlib::LineFallRate(2.0), 1e-15),
          "the points of a line give the rate of the line");
    Check(seqlib::LinesEnergy(std::vector<FallPoint>{{0.0, 1.0}}) == 0.0, "one point has no energy");
    Check(seqlib::LinesEnergy(std::vector<FallPoint>{{0.0, 0.0}, {1.0, 0.0}}) == 0.0, "nor does silence");
}

SEQLIB_TEST(envelope_fall, Samples)
{
    // A line over 1 unit in 1000 steps: the sum of (1 - i / 1000)^2 / 1000 for i from 1 to 1000 is
    // 999 x 1999 / (6 x 1000^2), within 1 / 1000 of 1 / 3.
    const std::vector<float> line = SampledLine(1.0, 0.001);
    const double kSum = 999.0 * 1999.0 / 6.0e6;

    // A fall of 20 dB a unit, sampled finely to -120 dB.
    std::vector<float> fall;
    for (int i = 0; i <= 60000; i++)
    {
        fall.push_back(static_cast<float>(std::pow(10.0, -20.0 * i * 1e-4 / 20.0)));
    }

    Check(Near(seqlib::SampledEnergy(line, 0.001), kSum, 1e-6), "each later sample counts for one step");
    Check(Near(seqlib::FallRateOfEnergy(seqlib::SampledEnergy(line, 0.001)), seqlib::LineFallRate(1.0), 2e-3),
          "a sampled line gives the rate of the line");
    Check(Near(seqlib::FallRateOfEnergy(seqlib::SampledEnergy(fall, 1e-4)), 20.0, 2e-3),
          "a fall in a straight line of dB gives its rate");
    Check(seqlib::SampledEnergy(std::vector<float>{1.0f}, 1.0) == 0.0, "one level has no energy");
    Check(seqlib::SampledEnergy(std::vector<float>{0.0f, 1.0f}, 1.0) == 0.0, "nor does a fall from silence");
}

SEQLIB_TEST(envelope_fall, Amplitude)
{
    const std::vector<FallPoint> points = {{1.0, 0.0}, {2.0, 0.8}, {2.0, 0.6}, {4.0, 0.2}};

    Check(seqlib::FallAmplitude(points, 0.0) == 0.0, "the first amplitude before the first point");
    Check(Near(seqlib::FallAmplitude(points, 1.5), 0.4, 1e-15), "a line between two points");
    Check(Near(seqlib::FallAmplitude(points, 3.0), 0.4, 1e-15), "a line after a jump");
    Check(seqlib::FallAmplitude(points, 9.0) == 0.2, "the last amplitude after the last point");
    Check(seqlib::FallAmplitude({}, 1.0) == 0.0, "no points have no amplitude");
}

SEQLIB_TEST(envelope_fall, LineShape)
{
    const auto line = [](double middle, double end)
    {
        return seqlib::IsLineToSilence(std::vector<FallPoint>{{1.0, 0.5}, {2.0, middle}, {3.0, end}});
    };

    Check(line(0.25, 0.0), "a line from any level at any time");
    Check(line(0.264, 0.0) && line(0.236, 0.0), "2.8 % of the start from the line is a line");
    Check(!line(0.266, 0.0) && !line(0.234, 0.0), "3.2 % of the start from the line isn't");
    Check(!line(0.5, 0.0), "a hold and a line isn't a line");
    Check(line(0.0, 0.4), "the first silent point ends the line");
    Check(line(0.00004, 0.0) && !line(0.00006, 0.0), "silence is 80 dB under the start");
    Check(seqlib::IsLineToSilence(std::vector<FallPoint>{{1.0, 0.5}, {1.0, 0.0}}), "a jump to silence is a line");
    Check(!seqlib::IsLineToSilence(HeldPoints(0.0, 20.0, 100.0)), "a straight line of decibels isn't");
    Check(!seqlib::IsLineToSilence(std::vector<FallPoint>{{0.0, 1.0}}), "nor is one point");
    Check(!seqlib::IsLineToSilence(std::vector<FallPoint>{{0.0, 0.0}, {1.0, 0.0}}), "nor is silence");
}

SEQLIB_TEST(envelope_fall, HeldFalls)
{
    // A hold of 0.5 and 20 dB in 1.5 cover 2 units, so that the hold is one of the 32 that the fit tries.
    const seqlib::HeldFall held = seqlib::FitHeldFall(HeldPoints(0.5, 20.0 / 1.5, 60.0));
    const seqlib::HeldFall plain = seqlib::FitHeldFall(HeldPoints(0.0, 30.0, 60.0));
    std::vector<FallPoint> sustained = HeldPoints(0.0, 12.0, 10.0);
    sustained.push_back({9.0, sustained.back().amplitude});
    const seqlib::HeldFall kept = seqlib::FitHeldFall(sustained);
    const std::vector<FallPoint> jump = {{0.0, 1.0}, {0.0, 0.5}};
    const seqlib::HeldFall shortest = seqlib::FitHeldFall(jump, 1.0);

    Check(Near(held.hold, 0.5, 1e-4) && Near(held.rate, 20.0 / 1.5, 1e-3), "the fit finds a hold and its rate");
    Check(plain.hold == 0.0 && Near(plain.rate, 30.0, 1e-3), "a straight line of decibels has no hold");
    Check(kept.hold == 0.0 && Near(kept.rate, 12.0, 1e-3), "a fall to an amplitude that it keeps ends there");
    Check(std::isinf(seqlib::FitHeldFall(jump).rate), "a fall of no time ends at once");
    Check(std::isfinite(shortest.rate) && shortest.rate > 6.0, "unless the fit covers a shortest time");
    Check(std::isinf(seqlib::FitHeldFall({}).rate), "no points end at once");
}

SEQLIB_TEST(envelope_fall, ToSilence)
{
    const std::vector<float> line = SampledLine(1.0, 0.001);
    const std::vector<FallPoint> decibels = HeldPoints(0.5, 20.0 / 1.5, 100.0);
    // Two lines, 1 to 0.5 in 0.1 and then to 0 at 1. The second reaches -14 dB after 0.9 (0.5 - 10^-0.7) / 0.5.
    std::vector<float> bent;
    for (int i = 0; i <= 1000; i++)
    {
        bent.push_back(static_cast<float>(i < 100 ? 1.0 - i / 200.0 : 0.5 * (1000 - i) / 900.0));
    }
    const double kCrossing = 0.1 + 0.9 * (0.5 - std::pow(10.0, -0.7)) / 0.5;

    const seqlib::HeldFall line_decay = seqlib::FitDecayToSilence(line, 0.001);
    const seqlib::HeldFall sampled = seqlib::FitDecayToSilence(LevelsOf(decibels), 0.001);
    const seqlib::HeldFall lines = seqlib::FitHeldFall(decibels);

    Check(line_decay.hold == 0.0 && Near(line_decay.rate, seqlib::LineFallRate(1.0), 2e-3),
          "a sampled line has the rate of the line and no hold");
    Check(Near(sampled.hold, 0.5, 1e-4) && Near(sampled.rate, 20.0 / 1.5, 1e-3), "another decay gets a hold");
    Check(Near(sampled.rate, lines.rate, 1e-6) && Near(sampled.hold, lines.hold, 1e-6), "the hold of its points");
    Check(Near(seqlib::FitReleaseToSilence(line, 0.001), seqlib::LineFallRate(1.0), 2e-3),
          "a release in a line has its rate");
    Check(Near(seqlib::FitReleaseToSilence(bent, 0.001), 14.0 / kCrossing, 1e-4),
          "another release reaches -14 dB when the fall does");
    Check(std::isinf(seqlib::FitReleaseToSilence({}, 1.0)), "no levels end at once");
}

SEQLIB_TEST(envelope_fall, LineCrossing)
{
    const std::vector<float> line = SampledLine(1.0, 0.001);
    const std::vector<float> long_line = SampledLine(2.5, 0.001);

    const double crossing = seqlib::CrossingRate(line, 0.001, 1.0, 14.0);
    const double long_crossing = seqlib::CrossingRate(long_line, 0.001, 1.0, 14.0);

    Check(Near(seqlib::LineCrossingRate(1.0), 17.489642447846897, 1e-15), "17.49 dB in a line of 1 unit");
    Check(Near(seqlib::LineCrossingRate(0.4) * 0.4, seqlib::LineCrossingRate(1.0), 1e-15),
          "the same decibels in the time of any line");
    Check(Near(seqlib::LineCrossingRate(1.0), crossing, 1e-5), "the crossing of a sampled line");
    Check(Near(seqlib::LineCrossingRate(2.5), long_crossing, 1e-5), "the crossing of a longer one");
    Check(std::isinf(seqlib::LineCrossingRate(0.0)), "a line of no time ends at once");
}

SEQLIB_TEST(envelope_fall, Crossing)
{
    const std::vector<float> fall = {1.0f, 0.1f, 0.01f, 0.0f};

    Check(Near(seqlib::CrossingRate(fall, 0.5, 1.0, 30.0), 40.0, 1e-6), "the time is interpolated in decibels");
    Check(Near(seqlib::CrossingRate(fall, 0.5, 10.0, 30.0), 120.0, 1e-6), "the decibels count from the start given");
    Check(std::isinf(seqlib::CrossingRate(fall, 0.5, 1.0, 300.0)), "a level that the fall never reaches");
    Check(std::isinf(seqlib::CrossingRate(fall, 0.5, 10.0, 10.0)), "a start of the levels under the crossing");
}
