// SPDX-License-Identifier: MIT

// A recorder that puts the output of a sequence player on the tracks of a Performance: the notes, the settings and
// presets of the parts of each track, the pitch, the tempo and the start of the frame of each tick. The player keeps
// the time. The recorder uses ticks, and fractions of a tick (TrackEvent::after). Where sequence players record in
// different ways, the recorder has an option (RecorderOptions).

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "seqlib/midi/performance.h"

namespace seqlib::midi
{

// Returns true for the kinds of event that are settings: every kind but a note-on, a note-off, a preset and a sound
// off. A setting applies to the notes of its part from its tick on.
bool IsSetting(EventKind kind);

// A switch of the new notes and changes of a track to another part: the tick, the MIDI track and the new part.
using PartSwitch = std::tuple<uint32_t, int, uint8_t>;

// A call of the recorder that set the preset of a track's part: SendPreset, or a part switch from part `from`.
// SendPreset sends the preset of note `note`: the id of the next note-on (Recorder::NextNote).
struct PresetCall
{
    uint8_t part = 0;
    int from = -1; // the part that a switch left, or -1 for SendPreset
    uint32_t preset = 0;
    uint32_t note = 0;
};

// What a track of a player has sent to MIDI: the MIDI track that the events of the track go to, the part that its new
// notes and changes go to, and the last values that each part was sent. A player keeps one for each of its tracks.
// Several tracks of a player may share a MIDI track. Give them different parts: `sent` and `pitch` contain the values
// of one track. The changes that another track makes to the same part aren't in them.
struct TrackOutput
{
    uint8_t midi_track = 0; // 0-15, an index into Performance::tracks
    uint8_t part = 0;

    // The last value of each setting of each part, and its last preset, by part and kind. For a part without a value of
    // a kind, the next value of that kind is always recorded.
    std::map<std::pair<uint8_t, EventKind>, int> sent;

    // The last pitch of each part in semitones. A part without an entry is at 0. For a part whose entry is empty, the
    // next pitch is always recorded.
    std::map<uint8_t, std::optional<float>> pitch;

    // For Recorder::ChangeNotePreset: the tick of the last call that set a preset, the calls of that tick in their
    // order, and, for each part that they set or read, the preset before the tick's first such call. A part without a
    // preset then has an empty entry.
    uint32_t preset_tick = 0;
    std::vector<PresetCall> preset_calls;
    std::map<uint8_t, std::optional<int>> presets_before;
};

// The rules in which sequence players record differently.
struct RecorderOptions
{
    // Where a setting goes among the events of its tick. True: before the events at the end of the tick that are
    // neither settings nor sound offs. Their `after` doesn't matter. False: before the note-ons and presets at the end
    // of the tick whose `after` is 0.
    bool settings_before_all_events = false;

    // Which earlier event of its tick a setting replaces. That's an event of the same kind on the same part. True: the
    // latest such event whose `after` is 0, anywhere before the place of the setting. False: only one in the run of
    // settings directly before that place. A setting that replaces none goes in as a new event.
    bool replace_anywhere_in_tick = false;

    // What a part switch does with the last values of the parts. True: the last settings, preset and pitch of the old
    // part are sent to the new part at once. They become the last values of the new part. A kind that the old part has
    // no value for keeps the value of the new part. False: the last values of the new part are dropped. The next
    // setting, preset and pitch of the new part are then always recorded.
    bool resend_on_switch = false;

    // Where the frame of a tick goes when the frame starts before the time of the first tick. True: at tick 0. False:
    // at a fractional tick below 0.
    bool frame_ticks_from_zero = false;

    // How far the pitch of a part has to move from its last pitch to be recorded, in semitones. 0 keeps every move.
    // Above 0, a move of this much or less is left out. A return to exactly 0 is always recorded.
    float pitch_tolerance = 0.0f;
};

// Records the output of a player on a Performance. The player passes the Performance, and the TrackOutput of the track
// concerned, to each call. The performance of a player can therefore be a type derived from Performance. The recorder
// keeps what the tracks of the player share: the id of the next note, the part switches, the parts that each MIDI track
// uses, the level scale and peak, and the approximations and warnings. It contains no pointer or reference. A copy of a
// recorder records apart from the original.
class Recorder
{
public:
    explicit Recorder(const RecorderOptions& options = {});

    const RecorderOptions& Options() const;

    // Records event `e` at `tick`, on part `part` of the track with `output`, or with a negative `part` on the part
    // that the new notes of the track go to. Emit sets e.tick and e.part. A setting whose `after` is 0 goes before
    // events at the end of the tick. The setting replaces an earlier value of the same setting in the tick.
    // RecorderOptions sets the events that the setting goes before, and the value that it replaces. Every other event
    // goes after the events recorded so far. Emit changes neither `sent`, `pitch`, the note ids nor PartsUsed(). A
    // note-on recorded with Emit keeps its e.note, 0 by default. CutAt treats a note-on with id 0 as no note.
    void Emit(Performance& perf, const TrackOutput& output, uint32_t tick, TrackEvent e, int part = -1) const;

    // Records setting `kind` at `value` for part `part` if the last value of the setting on the part is another. The
    // setting goes in where Emit() puts it. Returns true if it was recorded. A value is a byte. The pitch goes through
    // SendPitch().
    bool SendSetting(Performance& perf, TrackOutput& output, uint32_t tick, EventKind kind, uint8_t value,
                     int part = -1) const;

    // Records preset `preset` for the part that the new notes of the track go to, if the last preset of that part is
    // another. Returns true if it was recorded.
    bool SendPreset(Performance& perf, TrackOutput& output, uint32_t tick, uint32_t preset) const;

    // Gives note `note` on part `part` of the track the preset `preset` in place of the one that SendPreset sent for it
    // at `tick`, the track's last tick of a preset. Afterwards the tick's preset events and `output.sent` are those of
    // a recording that sent `preset` for the note from the start: a preset event comes directly before the note-on
    // unless the part already has the preset, the later notes of the tick keep the presets that SendPreset sent for
    // them, and a later switch of the tick sends the new part what the old part then has. The other events stay as they
    // are. A note-on directly follows its SendPreset in the recordings that this function changes: settings may come
    // between them, other events may not. A new preset event of a note whose note-on is gone goes before the next event
    // of a later preset call, or at the tick's end. Returns false, and changes nothing, if the track's last tick of a
    // preset isn't `tick`, the tick has no SendPreset of the note on the part, or the tick's preset events of the parts
    // aren't those that the calls sent.
    bool ChangeNotePreset(Performance& perf, TrackOutput& output, uint32_t tick, uint8_t part, uint32_t note,
                          uint32_t preset) const;

    // Records the pitch of part `part` in semitones, if it has moved from the last pitch of the part (pitch_tolerance).
    // A pitch between ticks comes `after` its tick. Such a pitch goes after the events recorded so far. Returns true if
    // the pitch was recorded.
    bool SendPitch(Performance& perf, TrackOutput& output, uint32_t tick, float semitones, int part = -1,
                   double after = 0) const;

    // Switches the new notes and changes of the track to the first part, below the part limit of the MIDI track, other
    // than the part that they go to now and on which `sounds(part)` is false. The switch is recorded in PartSwitches().
    // The new part is sent the last values of the old part, or the last values of the new part are dropped
    // (resend_on_switch). Returns false if no part was free.
    template <typename Sounds>
    bool Switch(Performance& perf, TrackOutput& output, uint32_t tick, Sounds sounds)
    {
        for (uint8_t part = 0; part < part_limits_[output.midi_track]; part++)
        {
            if (part != output.part && !sounds(part))
            {
                SwitchTo(perf, output, tick, part);
                return true;
            }
        }

        return false;
    }

    // Stops part `part` of the MIDI track at once (EventKind::kSoundOff), `after` its tick, for a note that the player
    // cuts there. A sound off stops every sound of its part. The stop is therefore recorded only if `sounds(part)` is
    // false: nothing else sounds on the part. Returns true if it was recorded.
    template <typename Sounds>
    bool StopPart(Performance& perf, const TrackOutput& output, uint32_t tick, uint8_t part, Sounds sounds,
                  double after = 0) const
    {
        if (sounds(part))
        {
            return false;
        }

        TrackEvent e;
        e.kind = EventKind::kSoundOff;
        e.after = after;
        Emit(perf, output, tick, e, part);

        return true;
    }

    // Returns the id that the next note will have. The ids start at 1.
    uint32_t NextNote() const;

    // Records a note-on of `key` at `velocity`, on the part that the new notes of the track go to. Returns the id of
    // the note.
    uint32_t NoteOn(Performance& perf, const TrackOutput& output, uint32_t tick, uint8_t key, uint8_t velocity);

    // Records the note-off of note `note` of `key` on part `part` of MIDI track `midi_track`, `after` its tick. The
    // note-off goes after the events recorded so far.
    void NoteOff(Performance& perf, uint8_t midi_track, uint32_t tick, uint8_t part, uint8_t key, uint32_t note,
                 double after = 0) const;

    // Records a tempo of `bpm` quarter notes a minute from `tick` on. A tempo at the tick of the last one replaces it.
    // Any other tempo goes in only if it differs from the last. A tempo of 0 or less is left out.
    void SetTempo(Performance& perf, uint32_t tick, double bpm) const;

    // Records where the frame of tick `tick` starts (Performance::frame_ticks). `start` becomes a fractional tick
    // between the two tick times around it, no later than `tick`. `tick_times` are the times of ticks 0 to `tick`, in
    // the unit of `start`. Each call appends one entry. Record the frame of each tick once, in the order of the ticks.
    void RecordFrameStart(Performance& perf, std::span<const double> tick_times, uint32_t tick, double start) const;

    // The parts that each MIDI track may use (16 by default), and those that it has used: one more than the highest
    // part that a switch or a note has gone to.
    void SetPartLimits(const std::array<uint8_t, kTracks>& limits);
    const std::array<uint8_t, kTracks>& PartsUsed() const;

    // The part switches, in the order they were made.
    const std::vector<PartSwitch>& PartSwitches() const;

    // Returns the expression controller (CC11) for `level`: `level` times the level scale, rounded and limited to
    // 0-127. The level scale is 1 by default.
    uint8_t Expression(double level) const;
    void SetLevelScale(double scale);

    // The highest level that RaiseLevelPeak() has been given, 0 at first.
    void RaiseLevelPeak(double level);
    double LevelPeak() const;

    // Counts an approximation that MIDI or a SoundFont makes of the output of the player, under the name `what`.
    void Approximate(const std::string& what);
    const std::map<std::string, uint32_t>& Approximations() const;

    // Adds a warning about the performance.
    void Warn(const std::string& text);
    const std::vector<std::string>& Warnings() const;

private:
    // The parts that each MIDI track may use until SetPartLimits() sets them.
    static constexpr uint8_t kDefaultPartLimit = 16;

    static constexpr std::array<uint8_t, kTracks> DefaultPartLimits()
    {
        std::array<uint8_t, kTracks> limits{};
        limits.fill(kDefaultPartLimit);

        return limits;
    }

    void SwitchTo(Performance& perf, TrackOutput& output, uint32_t tick, uint8_t part);

    // Counts part `part` among the parts that MIDI track `midi_track` has used (PartsUsed()).
    void MarkUsed(uint8_t midi_track, uint8_t part);

    RecorderOptions options_;
    uint32_t next_note_ = 1;
    std::vector<PartSwitch> part_switches_;
    std::array<uint8_t, kTracks> part_limits_ = DefaultPartLimits();
    std::array<uint8_t, kTracks> parts_used_{};
    double level_scale_ = 1.0;
    double level_peak_ = 0.0;
    std::map<std::string, uint32_t> approximations_;
    std::vector<std::string> warnings_;
};

// Leaves out every event after `end_tick`, and every event of a note that starts at `end_tick` or later. Returns the
// ids of the notes left out.
std::set<uint32_t> CutAt(Performance& perf, uint32_t end_tick);

// Moves every note-off after `end_tick` to `end_tick`.
void ClampNoteOffs(Performance& perf, uint32_t end_tick);

// Returns true if a note-on of `perf` comes at `tick` or later. A note-on with id 0 counts too.
bool StartsNote(const Performance& perf, uint32_t tick);

// Ends the tracks of `perf` at `end_tick`: the end of a pass of a loop, or the end of a sequence that doesn't loop. A
// note that starts before `end_tick` keeps its note-off, moved to `end_tick` if it comes later (ClampNoteOffs). Every
// other event after `end_tick`, and every event of a note that starts at `end_tick` or later, is left out (CutAt).
// Returns the ids of the notes left out. The tempo changes, the reverb times and `perf.end_tick` stay as they are.
inline std::set<uint32_t> EndPassAt(Performance& perf, uint32_t end_tick)
{
    ClampNoteOffs(perf, end_tick);

    return CutAt(perf, end_tick);
}

// Ends `perf` at `end_tick`, where its last sound ends: EndPassAt, and every tempo change and reverb time after
// `end_tick` is left out. The first reverb time stays: it counts from tick 0. `perf.end_tick` stays as it is.
void EndAt(Performance& perf, uint32_t end_tick);

// Returns the index of `key` in `presets`. A key that isn't there yet is added at the end.
template <typename Key>
uint32_t PresetIndex(std::vector<Key>& presets, const Key& key)
{
    for (std::size_t i = 0; i < presets.size(); i++)
    {
        if (presets[i] == key)
        {
            return static_cast<uint32_t>(i);
        }
    }

    presets.push_back(key);

    return static_cast<uint32_t>(presets.size() - 1);
}

} // namespace seqlib::midi
