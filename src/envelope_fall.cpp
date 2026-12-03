// SPDX-License-Identifier: MIT

#include "seqlib/envelope_fall.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <span>
#include <vector>

namespace seqlib
{
namespace
{

constexpr double kInfinity = std::numeric_limits<double>::infinity();

// A fall to silence is a straight line when each amplitude lies within this share of the start of the line.
constexpr double kLineShare = 0.03;

// The share of the start of a fall at which it counts as silent: -80 dB.
constexpr double kSilentShare = 1e-4;

// The decibels under the start that the fit of a hold and a rate covers.
constexpr double kHeldFallFitDb = 20.0;

// The decibels under the start that a release in another shape than a line reaches at the time of the fall.
constexpr double kReleaseFitDb = 14.0;

// The holds and the points of the fall that the fit of a hold and a rate tries.
constexpr int kFitHolds = 32;
constexpr int kFitPoints = 64;

// The lowest amplitude that the fit of a hold and a rate reads, as a share of the start.
constexpr double kLowestShare = 1e-6;

// An amplitude in decibels, with silence at -200 dB.
double Db(double amplitude)
{
    return amplitude > 1e-10 ? 20.0 * std::log10(amplitude) : -200.0;
}

// The points of a fall sampled every `step` units of time.
std::vector<FallPoint> SampledPoints(std::span<const float> levels, double step)
{
    std::vector<FallPoint> points;
    points.reserve(levels.size());
    for (const float level : levels)
    {
        points.push_back({.time = static_cast<double>(points.size()) * step, .amplitude = level});
    }

    return points;
}

// The time at which the fall between `points` first reaches `amplitude`, or the time of the last point.
double TimeOfAmplitude(std::span<const FallPoint> points, double amplitude)
{
    for (std::size_t i = 1; i < points.size(); i++)
    {
        const auto [t0, a0] = points[i - 1];
        const auto [t1, a1] = points[i];
        if (a1 <= amplitude)
        {
            return a0 == a1 ? t0 : t0 + (t1 - t0) * (a0 - amplitude) / (a0 - a1);
        }
    }

    return points.back().time;
}

} // namespace

double FallRateOfEnergy(double energy)
{
    if (energy <= 0.0)
    {
        return kInfinity;
    }

    return 10.0 / (energy * std::numbers::ln10);
}

double LinesEnergy(std::span<const FallPoint> points)
{
    if (points.size() < 2 || points[0].amplitude <= 0.0)
    {
        return 0.0;
    }

    const double start = points[0].amplitude;
    double energy = 0.0;
    for (std::size_t i = 1; i < points.size(); i++)
    {
        const double before = points[i - 1].amplitude / start;
        const double after = points[i].amplitude / start;
        energy += (points[i].time - points[i - 1].time) * (before * before + before * after + after * after) / 3.0;
    }

    return energy;
}

double SampledEnergy(std::span<const float> levels, double step)
{
    if (levels.size() < 2 || levels[0] <= 0.0f)
    {
        return 0.0;
    }

    const double start = levels[0];
    double energy = 0.0;
    for (std::size_t i = 1; i < levels.size(); i++)
    {
        const double level = levels[i] / start;
        energy += level * level * step;
    }

    return energy;
}

double LineFallRate(double time)
{
    if (time <= 0.0)
    {
        return kInfinity;
    }

    return kLineFallDb / time;
}

double LineCrossingRate(double time)
{
    if (time <= 0.0)
    {
        return kInfinity;
    }

    return kReleaseFitDb / ((1.0 - std::pow(10.0, -kReleaseFitDb / 20.0)) * time);
}

double FallAmplitude(std::span<const FallPoint> points, double time)
{
    if (points.empty())
    {
        return 0.0;
    }

    for (std::size_t i = 1; i < points.size(); i++)
    {
        const auto [t0, a0] = points[i - 1];
        const auto [t1, a1] = points[i];
        if (time <= t1)
        {
            return t1 > t0 ? a0 + (a1 - a0) * std::max(time - t0, 0.0) / (t1 - t0) : a1;
        }
    }

    return points.back().amplitude;
}

bool IsLineToSilence(std::span<const FallPoint> points)
{
    if (points.size() < 2 || points[0].amplitude <= 0.0)
    {
        return false;
    }

    const double start = points[0].amplitude;
    const auto silent =
        std::ranges::find_if(points, [start](const FallPoint& p) { return p.amplitude <= kSilentShare * start; });
    const FallPoint& end = silent == points.end() ? points.back() : *silent;

    const double time = end.time - points[0].time;
    if (time <= 0.0)
    {
        return true;
    }

    for (const FallPoint& p : points.first(static_cast<std::size_t>(&end - points.data()) + 1))
    {
        const double line = start + (end.amplitude - start) * (p.time - points[0].time) / time;
        if (std::abs(p.amplitude - line) >= kLineShare * start)
        {
            return false;
        }
    }

    return true;
}

HeldFall FitHeldFall(std::span<const FallPoint> points, double shortest)
{
    if (points.empty() || points[0].amplitude <= 0.0)
    {
        return {.rate = kInfinity};
    }

    const double start = points[0].amplitude;
    const double last = points.back().amplitude / start;
    const double lowest = std::max(last, std::pow(10.0, -kHeldFallFitDb / 20.0)) * start;
    const double span = std::max(TimeOfAmplitude(points, lowest) - points[0].time, shortest);

    // The fall in decibels under its start at points through the span.
    std::array<double, kFitPoints> times{};
    std::array<double, kFitPoints> falls{};
    for (int i = 0; i < kFitPoints; i++)
    {
        times[i] = span * (i + 0.5) / kFitPoints;
        falls[i] = -20.0 * std::log10(std::max(FallAmplitude(points, points[0].time + times[i]) / start, kLowestShare));
    }

    // Each hold gets the rate that fits the points best by least squares. The best of them gives the fit.
    HeldFall fit{.rate = kInfinity};
    double best = std::numeric_limits<double>::max();
    for (int h = 0; h < kFitHolds; h++)
    {
        const double hold = span * h / kFitHolds;
        double error = 0.0;
        double xx = 0.0;
        double xy = 0.0;
        double yy = 0.0;
        for (int i = 0; i < kFitPoints; i++)
        {
            const double y = falls[i];
            if (times[i] <= hold)
            {
                error += y * y;
                continue;
            }

            const double x = times[i] - hold;
            xx += x * x;
            xy += x * y;
            yy += y * y;
        }
        if (xx <= 0.0 || xy <= 0.0)
        {
            continue;
        }

        error += yy - xy * xy / xx;
        if (error < best)
        {
            best = error;
            fit = {.hold = hold, .rate = xy / xx};
        }
    }

    return fit;
}

HeldFall FitDecayToSilence(std::span<const float> levels, double step)
{
    const std::vector<FallPoint> points = SampledPoints(levels, step);
    if (IsLineToSilence(points))
    {
        return {.rate = FallRateOfEnergy(SampledEnergy(levels, step))};
    }

    return FitHeldFall(points);
}

double FitReleaseToSilence(std::span<const float> levels, double step)
{
    if (IsLineToSilence(SampledPoints(levels, step)))
    {
        return FallRateOfEnergy(SampledEnergy(levels, step));
    }

    return levels.empty() ? kInfinity : CrossingRate(levels, step, levels[0], kReleaseFitDb);
}

double CrossingRate(std::span<const float> levels, double step, double start, double db)
{
    const double start_db = Db(start);
    for (std::size_t i = 1; i < levels.size(); i++)
    {
        const double now = Db(levels[i]) - start_db;
        if (now <= -db)
        {
            const double before = Db(levels[i - 1]) - start_db;
            const double fraction = before > now ? (before + db) / (before - now) : 1.0;
            const double time = (static_cast<double>(i - 1) + fraction) * step;
            return time > 0.0 ? db / time : kInfinity;
        }
    }

    return kInfinity;
}

} // namespace seqlib
