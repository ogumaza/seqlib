// SPDX-License-Identifier: MIT

// The unrolled loop of one channel: the body that both forms of UnrollLoop() call (loop.h and sf2/samples.h). The
// header is private and isn't installed.

#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace seqlib::detail
{

// A channel's points with its loop unrolled, and the loop's new bounds.
struct UnrolledChannel
{
    std::vector<int16_t> points;
    uint32_t loop_start = 0;
    uint32_t loop_end = 0;
};

// Returns `points` with the loop from `loop_start` to `loop_end` unrolled as UnrollLoop() describes: the loop starts at
// or after `min_start`, has at least `min_before` repeated points before it and is at least `min_length` points long.
// `after` points from the loop's start follow it. Points after the loop's end are left out. The loop requires
// loop_start < loop_end <= the count of points.
UnrolledChannel UnrollChannel(std::span<const int16_t> points, uint32_t loop_start, uint32_t loop_end,
                              uint32_t min_start, uint32_t min_before, uint32_t min_length, uint32_t after);

} // namespace seqlib::detail
