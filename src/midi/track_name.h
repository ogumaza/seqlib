// SPDX-License-Identifier: MIT

// The names of the tracks of a performance, for the performance writer and the SFZ track files. The header is private
// and isn't installed.

#pragma once

#include <cstddef>
#include <string>

#include "seqlib/midi/performance.h"

namespace seqlib::detail
{

// The name of the MIDI tracks of track `t`: the name of the track in `perf`, or midi::DefaultTrackName(t) for a track
// without one.
inline std::string TrackName(const midi::Performance& perf, int t)
{
    const std::string& name = perf.track_names[static_cast<std::size_t>(t)];
    return name.empty() ? midi::DefaultTrackName(t) : name;
}

} // namespace seqlib::detail
