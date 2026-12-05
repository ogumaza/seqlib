// SPDX-License-Identifier: MIT

// SoundFont samples: the samples of a wave that seqlib/loop.h has prepared, and the loop of a sample.

#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "seqlib/loop.h"
#include "seqlib/sf2/soundfont.h"

namespace seqlib::sf2
{

// The 8/32/8 rule of the SoundFont format: the fewest points that a looping sample may have before and after its loop,
// and in the loop.
inline constexpr uint32_t kLoopPadding = 8;
inline constexpr uint32_t kMinLoop = 32;

// Adds the channels of `wave` to `sf` as samples that play at `sample_rate` Hz, with `root_key` as their root key. One
// channel becomes a mono sample named `name`. Two or more channels become a linked left and right pair from the first
// two, named `name` with "L" and "R" after it. A wave of two or more points that doesn't loop gets loop points around
// all its data. Some synths check unused loops too. Returns the indexes of the samples in `sf.samples`. Throws
// std::runtime_error if `sf` then contains more than 65,535 samples.
std::vector<uint16_t> AddSamples(SoundFont& sf, PreparedWave wave, const std::string& name, uint32_t sample_rate,
                                 uint8_t root_key);

// Unrolls the loop of `sample` in place, as seqlib::UnrollLoop() does for a channel: the loop then starts at or after
// `min_start`, has at least `min_before` repeated points before it and is at least `min_length` points long, and
// `after` points from its start follow it. Points after the loop's end are left out: a looping sample never plays
// them. A sample without a loop (loop_end <= loop_start) stays as it is, an empty one included. A loop requires
// loop_end <= the count of points.
void UnrollLoop(Sample& sample, uint32_t min_start, uint32_t min_before, uint32_t min_length, uint32_t after);

} // namespace seqlib::sf2
