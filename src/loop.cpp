// SPDX-License-Identifier: MIT

// Loop preparation for SoundFont 2 and SFZ samples (see loop.h).

#include "seqlib/loop.h"

#include <algorithm>
#include <span>
#include <utility>
#include <vector>

#include "seqlib/sf2/samples.h"
#include "unroll.h"

namespace seqlib
{
namespace
{

// The samples of an empty channel: a sample requires at least one point.
constexpr int16_t kSilence[] = {0};

// The samples that PrepareForSoundFont appends from the loop start for interpolation. The format requires 8 points
// after the loop.
constexpr uint32_t kSoundFontTail = 32;

// The fewest samples that PrepareForSfz repeats before the loop, puts in the loop and appends after it.
constexpr uint32_t kSfzMinimum = 64;

} // namespace

namespace detail
{

UnrolledChannel UnrollChannel(std::span<const int16_t> points, uint32_t loop_start, uint32_t loop_end,
                              uint32_t min_start, uint32_t min_before, uint32_t min_length, uint32_t after)
{
    const uint32_t ls = loop_start, len = loop_end - loop_start;
    const std::span<const int16_t> body = points.subspan(ls, len);
    uint32_t before = 0;
    while (ls + before * len < min_start || before * len < min_before)
    {
        before++;
    }

    uint32_t reps = 1;
    while (reps * len < min_length)
    {
        reps++;
    }

    UnrolledChannel u;
    std::vector<int16_t>& out = u.points;
    out.assign(points.begin(), points.begin() + ls);
    for (uint32_t i = 0; i < before; i++)
    {
        out.insert(out.end(), body.begin(), body.end());
    }

    u.loop_start = static_cast<uint32_t>(out.size());
    for (uint32_t i = 0; i < reps; i++)
    {
        out.insert(out.end(), body.begin(), body.end());
    }
    u.loop_end = static_cast<uint32_t>(out.size());

    for (uint32_t i = 0; i < after; i++)
    {
        out.push_back(body[i % len]);
    }

    return u;
}

} // namespace detail

PreparedWave UnrollLoop(const Pcm& pcm, uint32_t min_start, uint32_t min_before, uint32_t min_length, uint32_t after)
{
    PreparedWave w;
    w.loop = pcm.loop;
    for (const auto& ch : pcm.channels)
    {
        const std::span<const int16_t> src = ch.empty() ? std::span<const int16_t>(kSilence) : std::span(ch);
        if (!pcm.loop)
        {
            w.channels.emplace_back(src.begin(), src.end());
            continue;
        }

        detail::UnrolledChannel u =
            detail::UnrollChannel(src, pcm.loop_start, pcm.loop_end, min_start, min_before, min_length, after);
        w.loop_start = u.loop_start;
        w.loop_end = u.loop_end;
        w.channels.push_back(std::move(u.points));
    }

    return w;
}

PreparedWave PrepareForSoundFont(const Pcm& pcm)
{
    return UnrollLoop(pcm, sf2::kLoopPadding, 0, sf2::kMinLoop, kSoundFontTail);
}

PreparedWave PrepareForSfz(const Pcm& pcm, uint32_t crossfade)
{
    return UnrollLoop(pcm, 0, std::max(crossfade, kSfzMinimum), kSfzMinimum, kSfzMinimum);
}

uint32_t SfzLoopCrossfade(uint32_t sample_rate)
{
    return (sample_rate * 4 + 999) / 1000;
}

uint32_t SfzLoopCrossfade(float sample_rate)
{
    return static_cast<uint32_t>((sample_rate * 4.0f + 999.0f) / 1000.0f);
}

} // namespace seqlib
