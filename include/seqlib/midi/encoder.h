// SPDX-License-Identifier: MIT

// Standard MIDI File encoding: variable-length quantities, the header and track chunks, the bytes of meta, tempo and
// system exclusive events, and an encoder for the events of a track in time order.

#pragma once

#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <vector>

namespace seqlib::midi
{

// Status bytes. A channel message has its channel in the low four bits of its status byte.
namespace status
{

constexpr uint8_t kNoteOff = 0x80;
constexpr uint8_t kNoteOn = 0x90;
constexpr uint8_t kKeyPressure = 0xA0;
constexpr uint8_t kControl = 0xB0;
constexpr uint8_t kProgram = 0xC0;
constexpr uint8_t kChannelPressure = 0xD0;
constexpr uint8_t kPitchBend = 0xE0;
constexpr uint8_t kSysEx = 0xF0;
constexpr uint8_t kSysExEnd = 0xF7; // in a file, also the start of an escape event
constexpr uint8_t kMeta = 0xFF;     // in a file, the start of a meta event

// The halves of a channel message's status byte: the kind of message, and the channel.
constexpr uint8_t kKindMask = 0xF0;
constexpr uint8_t kChannelMask = 0x0F;

} // namespace status

// Meta events: their types (the byte after the 0xFF of a meta event), and values that seqlib writes in them.
namespace meta
{

constexpr uint8_t kText = 0x01;
constexpr uint8_t kTrackName = 0x03;
constexpr uint8_t kMarker = 0x06;
constexpr uint8_t kEndOfTrack = 0x2F;
constexpr uint8_t kTempo = 0x51;
constexpr uint8_t kTimeSignature = 0x58;

// The last two bytes of a time signature that seqlib writes: a metronome click every 24 MIDI clocks, and 8 notated 32nd
// notes in a quarter note.
constexpr uint8_t kClocksPerClick = 24;
constexpr uint8_t kThirtySecondNotesPerQuarter = 8;

// The largest value that the three bytes of a tempo event can store, in microseconds per quarter note.
constexpr uint32_t kMaxMicrosPerQuarter = 0xFFFFFF;

} // namespace meta

// Appends `v` as a variable-length quantity: 7 bits a byte, most significant first, with the top bit set on all but the
// last.
void AppendVlq(std::vector<uint8_t>& out, uint32_t v);

// Appends the header chunk (MThd) of a file in `format` with `tracks` tracks, timed in ticks of 1/`division` of a
// quarter note.
void AppendHeader(std::vector<uint8_t>& out, uint16_t format, uint16_t tracks, uint16_t division);

// Appends a track chunk (MTrk) whose data is `body`.
void AppendTrack(std::vector<uint8_t>& out, std::span<const uint8_t> body);

// Returns the bytes of a meta event of `type` that contains `text`: 0xFF, the type, the length of the text and the
// text.
std::vector<uint8_t> MetaEvent(uint8_t type, const std::string& text);

// Returns the bytes of a tempo event of `micros_per_quarter` microseconds per quarter note. The event contains only the
// low 24 bits of the value.
std::vector<uint8_t> TempoEvent(uint32_t micros_per_quarter);

// Returns the Universal Real Time system exclusive message to every device with the sub-IDs `sub_id_1` and `sub_id_2`
// and the data bytes `data`: F0 7F 7F, the sub-IDs, the data and F7. Throws std::invalid_argument if a sub-ID or a data
// byte is above 127.
std::vector<uint8_t> UniversalRealTime(uint8_t sub_id_1, uint8_t sub_id_2, std::initializer_list<uint8_t> data);

// Returns the bytes of the event that contains the system exclusive message `message`, from its F0 to its F7: F0, the
// number of bytes after F0 as a variable-length quantity, then those bytes. Throws std::invalid_argument for a message
// that doesn't start with F0 and end with F7, or that has a byte above 127 between them.
std::vector<uint8_t> SysExEvent(std::span<const uint8_t> message);

// Builds the data of a track chunk from events in time order, with delta times in MIDI ticks.
class TrackEncoder
{
public:
    void Event(uint64_t tick, std::initializer_list<uint8_t> bytes);

    // Adds an event whose bytes are already encoded, such as a stored meta event.
    void Event(uint64_t tick, std::span<const uint8_t> bytes);

    void Meta(uint64_t tick, uint8_t type, const std::string& text);

    // A tempo change to `bpm` quarter notes a minute. The event stores the tempo in microseconds per quarter note,
    // rounded to the nearest and clamped to 1..0xFFFFFF.
    void Tempo(uint64_t tick, double bpm);

    // Ends the track at `tick`, or at the tick of the last event when that comes later.
    void End(uint64_t tick);

    // Returns the data of the track, without the ID and the size of the chunk.
    const std::vector<uint8_t>& Data() const;

    // Appends the track chunk: its ID, its size and its data.
    void AppendTo(std::vector<uint8_t>& out) const;

private:
    // The largest delta time that fits a variable-length quantity of four bytes.
    static constexpr uint32_t kMaxDelta = 0x0fffffff;

    // Writes the delta from the previous event. Clamps a time before that event to the tick of the event. A sequence
    // that jumps back and then finishes can end before its loop-end marker. Splits oversized deltas with empty text
    // events.
    void Delta(uint64_t tick);

    std::vector<uint8_t> data_;
    uint64_t last_ = 0; // the MIDI tick of the last event
};

} // namespace seqlib::midi
