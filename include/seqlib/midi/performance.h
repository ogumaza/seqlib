// SPDX-License-Identifier: MIT

// A performance: the tempo, the notes, the controllers and the presets that a player plays on the tracks of a sequence.
// performance_writer.h writes it as MIDI.

#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace seqlib::midi
{

// Event types, with the fields used by each. A kind above the named ones sets a controller (see ControlKind). A switch
// over EventKind can't name such a kind as a case without a -Wswitch warning. Test for it in the default branch.
enum class EventKind : uint8_t
{
    kNoteOn,     // key, value: velocity
    kNoteOff,    // key
    kPreset,     // preset: the index of a SoundFont preset, sent as CC0 = preset / 128 and program = preset % 128
    kVolume,     // value: 0-127 (CC7)
    kExpression, // value: 0-127 (CC11)
    kPan,        // value: 0-127, 64 centre (CC10)
    kPitch,      // semitones: the pitch bend
    kModulation, // value: 0-127 (CC1)
    kReverb,     // value: reverb send (CC91)
    kChorus,     // value: chorus send (CC93)
    kSoundOff,   // cut every sound on the channel at once (CC120)
};

// The first kind that sets a controller.
constexpr uint8_t kFirstControlKind = 128;

// Returns the kind of an event that sets controller `controller` (0-127) to its value. These kinds sort after the named
// ones, in the order of their controllers.
constexpr EventKind ControlKind(uint8_t controller)
{
    return static_cast<EventKind>(kFirstControlKind + (controller & 0x7f));
}

// Returns true if events of `kind` set a controller.
constexpr bool IsControlKind(EventKind kind)
{
    return static_cast<uint8_t>(kind) >= kFirstControlKind;
}

// Returns the controller that events of `kind` set, for a kind that ControlKind() returns.
constexpr uint8_t ControllerOf(EventKind kind)
{
    return static_cast<uint8_t>(static_cast<uint8_t>(kind) - kFirstControlKind);
}

// The number of tracks in a performance.
constexpr int kTracks = 16;

// The number of keys: MIDI keys 0 to 127.
constexpr int kKeys = 128;

// The number of programs in a bank. Preset i plays bank i / kProgramsPerBank and program i % kProgramsPerBank.
constexpr uint32_t kProgramsPerBank = 128;

// General MIDI drum channel (channel 10).
constexpr int kDrumChannel = 9;

// An event on the timeline of a track.
//
// MIDI has one set of controllers per channel. A channel of a player can keep other settings than the later notes of
// the track, such as a release tail that the track has detached. Such notes go on another part of the track. The MIDI
// writer assigns another channel to each part that plays a note while channels last. The writer drops the events of a
// part without notes. The changes of the track go to the part that its new notes go to. The events of a note go to its
// part.
//
// An event belongs to the frame of the player that its tick is processed in (Performance::frame_ticks). An event
// between ticks, such as a pitch that a sweep reaches in a frame between them, comes `after` its tick by the fraction
// of a tick at which its frame starts. An event after the last tick comes as many ticks after it as its frame starts,
// at the last tempo.
struct TrackEvent
{
    uint32_t tick = 0;
    EventKind kind = EventKind::kNoteOn;
    uint8_t key = 0; // 0-127
    uint8_t value = 0;
    uint32_t preset = 0;
    float semitones = 0.0f;
    uint32_t note = 0; // NoteOn/NoteOff ID, starting at 1; distinguishes overlapping notes of the same key
    uint8_t part = 0;  // the part of the track, 0 for its first
    double after = 0;  // 0, between 0 and 1 for a frame between ticks, or more after the last tick
};

// The tempo of a performance, the events of its tracks, its main loop, its length and its reverb times.
struct Performance
{
    // A tempo change.
    struct Tempo
    {
        uint32_t tick = 0;
        double bpm = 120.0; // quarter notes (`timebase` ticks) per minute
    };

    // A change of the reverb time: the time in seconds in which the reverb falls by 60 dB.
    struct ReverbTime
    {
        uint32_t tick = 0;
        double seconds = 0;
    };

    // The main loop, in ticks.
    struct Loop
    {
        uint32_t start = 0, end = 0;
    };

    uint32_t timebase = 48; // ticks per quarter note
    std::vector<Tempo> tempo;
    std::array<std::vector<TrackEvent>, kTracks> tracks;

    // The name of each track, for its MIDI tracks. An empty name becomes DefaultTrackName(t).
    std::array<std::string, kTracks> track_names;

    // The start of the frame of each tick, in fractional ticks. MIDI events are placed at these positions. Without an
    // entry, an event is placed at its tick.
    std::vector<double> frame_ticks;

    uint32_t end_tick = 0;
    std::optional<Loop> loop; // if it loops

    // The reverb times, in order of tick (see reverb.h). The first counts from tick 0. Without one, the reverb has the
    // default of the player.
    std::vector<ReverbTime> reverb_times;
};

// Returns the number of notes that `perf` plays.
uint32_t NoteCount(const Performance& perf);

// Returns true if a MIDI file marks `loop`: it ends after it starts. The performance writer and the reverb messages
// ignore any other loop.
inline bool MarksLoop(const std::optional<Performance::Loop>& loop)
{
    return loop && loop->end > loop->start;
}

// Returns the name of track `t` when the track has no name: "Track <t>".
inline std::string DefaultTrackName(int t)
{
    return "Track " + std::to_string(t);
}

} // namespace seqlib::midi
