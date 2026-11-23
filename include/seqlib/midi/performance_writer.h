// SPDX-License-Identifier: MIT

// Standard MIDI File output for a Performance.

#pragma once

#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "seqlib/midi/performance.h"

namespace seqlib::midi
{

// MIDI channel allocation, bend ranges and conversion warnings.
struct MidiReport
{
    int channels = 0;                       // MIDI channels used
    std::array<int, kTracks> bend_ranges{}; // the pitch bend range of each track (RPN 0), in semitones
    uint32_t cut_notes = 0;                 // overlapping notes cut short for lack of channels
    std::set<uint32_t> channel_10_presets;  // presets that MIDI channel 10 plays
    std::vector<std::string> warnings;
};

// Where an event goes in MIDI time, given the frame of its tick (Performance::frame_ticks). In either timing, each
// event stays on its side of a loop marker. An event at or after the tick of the marker comes no earlier than the
// marker. An event before that tick comes at least one MIDI tick before the marker. A player that loops at the marker
// could otherwise skip an event on the MIDI tick of the marker.
enum class FrameTiming
{
    // At the start of its frame, but never after its tick.
    kNotAfterTick,

    // At the start of its frame, even after its tick, for a player that runs a tick at the start of a later frame.
    kFrameStart,
};

// Options for WriteMidi().
struct MidiOptions
{
    FrameTiming frame_timing = FrameTiming::kNotAfterTick;
};

// Writes Format 1 MIDI: a conductor track for tempo and loop markers, plus a track for each sequence track/channel
// pair. The loop of the performance counts only if it ends after it starts. Uses at least 7680 ticks per quarter note,
// with an integer number of MIDI ticks per performance tick. Places events at the start of their frame
// (Performance::frame_ticks). SoundFont preset i uses CC0 = i / 128 and program = i % 128. Fills `report` with
// allocation details and warnings.
//
// Each part of a track (TrackEvent::part) that plays a note gets a channel of its own while channels last. A part with
// notes but no channel plays on the channels of the first part of the track. The events of a part without notes are
// dropped. A MIDI channel supports one active note per key. Repeated strikes that overlap therefore get extra channels
// (layers) with matching controllers, up to the 16-channel limit. Allocates in track order, and uses channel 10 (index
// 9, General MIDI drums) last. Synths use bank 128 for that channel regardless of bank select. Records the presets of
// channel 10 in `report`. sf2::AddChannel10Copy then copies each of them to that bank.
//
// A player that jumps back to the loopStart marker keeps the tempo that it was playing. Every pass of the loop starts
// at the right tempo only when `perf.tempo` has a change at the start tick of the loop. WriteMidi writes that change
// after the loopStart marker and CC111. It adds no such change itself.
std::vector<uint8_t> WriteMidi(const Performance& perf, const std::string& title, MidiReport& report,
                               const MidiOptions& options = {});

} // namespace seqlib::midi
