// SPDX-License-Identifier: MIT

// Loop preparation for SoundFont 2 and SFZ samples.

#pragma once

#include <cstdint>
#include <vector>

#include "seqlib/pcm.h"

namespace seqlib
{

// Samples and loop bounds prepared for SoundFont or SFZ output.
struct PreparedWave
{
    std::vector<std::vector<int16_t>> channels;
    bool loop = false;
    uint32_t loop_start = 0, loop_end = 0;
};

// Unrolls the loop of `pcm` so it starts at or after `min_start`, has at least `min_before` repeated samples before it,
// and is at least `min_length` samples long. Appends `after` samples from the loop start for interpolation. An empty
// channel becomes one silent sample. Playback is unchanged. A loop requires loop_start < loop_end <= the length of each
// channel.
PreparedWave UnrollLoop(const Pcm& pcm, uint32_t min_start, uint32_t min_before, uint32_t min_length, uint32_t after);

// Repeats loop data to meet SoundFont requirements: 8 samples before the loop, at least 32 within it and 8 after it.
// Appends 32 samples from the loop start for interpolation. Playback is unchanged.
PreparedWave PrepareForSoundFont(const Pcm& pcm);

// Prepares samples for sfizz. The loop crossfade in sfizz spans at least 1 ms and blends the loop end with data before
// the loop start. Prepends repeated loop data: `crossfade` samples, and at least 64. The crossfade then blends
// identical samples. Extends the loop to at least 64 samples and appends 64 samples from its start for interpolation.
// Playback is unchanged. For a crossfade of 4 ms, pass SfzLoopCrossfade(rate).
PreparedWave PrepareForSfz(const Pcm& pcm, uint32_t crossfade);

// The crossfade of 4 ms for PrepareForSfz at `sample_rate` in hertz: (sample_rate * 4 + 999) / 1000 samples, which is
// 4 ms rounded up to a whole sample.
uint32_t SfzLoopCrossfade(uint32_t sample_rate);

// The same for a rate as a float, worked out in float as (sample_rate * 4 + 999) / 1000. It equals the integer form for
// every whole rate up to 96000 Hz. On a fractional rate it isn't a true ceiling: 32000.1 Hz gives 128, not 129.
uint32_t SfzLoopCrossfade(float sample_rate);

} // namespace seqlib
