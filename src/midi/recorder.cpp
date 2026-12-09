// SPDX-License-Identifier: MIT

// A recorder of the output of a player (see recorder.h).

#include "seqlib/midi/recorder.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "midi/values.h"

namespace seqlib::midi
{
namespace
{

// Part `part`, or with a negative `part` the part that the new notes of the track go to.
uint8_t PartOf(const TrackOutput& output, int part)
{
    return static_cast<uint8_t>(part >= 0 ? part : output.part);
}

// Stores `value` as the last value of `kind` on part `part` in `output`. Returns false, and stores nothing, when that's
// the last value already.
bool StoreSent(TrackOutput& output, uint8_t part, EventKind kind, int value)
{
    const auto sent = output.sent.find({part, kind});
    if (sent != output.sent.end() && sent->second == value)
    {
        return false;
    }

    output.sent[{part, kind}] = value;

    return true;
}

// Adds `call` to the preset calls of the track's tick `tick` (TrackOutput::preset_calls), with the presets that its
// parts have before the tick's first call. A call of another tick starts the list again.
void LogPresetCall(TrackOutput& output, uint32_t tick, const PresetCall& call)
{
    if (output.preset_calls.empty() || output.preset_tick != tick)
    {
        output.preset_tick = tick;
        output.preset_calls.clear();
        output.presets_before.clear();
    }

    for (const int part : {static_cast<int>(call.part), call.from})
    {
        const auto at = static_cast<uint8_t>(part);
        if (part >= 0 && !output.presets_before.contains(at))
        {
            const auto sent = output.sent.find({at, EventKind::kPreset});
            output.presets_before[at] = sent != output.sent.end() ? std::optional<int>(sent->second) : std::nullopt;
        }
    }
    output.preset_calls.push_back(call);
}

// Plays the preset calls `calls` again from the presets `presets` of their parts. Returns the preset of the event that
// each call sends, or none for a call that sends none. `presets` ends as the presets of the parts after the calls.
std::vector<std::optional<int>> PlayPresetCalls(const std::vector<PresetCall>& calls,
                                                std::map<uint8_t, std::optional<int>>& presets, bool resend_on_switch)
{
    std::vector<std::optional<int>> sent;
    for (const PresetCall& call : calls)
    {
        std::optional<int>& to = presets[call.part];
        if (call.from < 0)
        {
            const auto preset = static_cast<int>(call.preset);
            sent.push_back(to != preset ? std::optional<int>(preset) : std::nullopt);
            to = preset;
        }
        else if (resend_on_switch)
        {
            const std::optional<int> from = presets[static_cast<uint8_t>(call.from)];
            sent.push_back(from);
            if (from)
            {
                to = from;
            }
        }
        else
        {
            sent.push_back(std::nullopt);
            to.reset();
        }
    }

    return sent;
}

// The events of tick `tick` at the end of `events`: the index of the first, and the indexes of the tick's preset
// events on the parts of `parts`, in their order.
struct TickPresets
{
    std::size_t first = 0;
    std::vector<std::size_t> sent_at;
};

TickPresets FindTickPresets(const std::vector<TrackEvent>& events, uint32_t tick,
                            const std::map<uint8_t, std::optional<int>>& parts)
{
    TickPresets found;
    found.first = events.size();
    while (found.first > 0 && events[found.first - 1].tick >= tick)
    {
        found.first--;
    }

    for (std::size_t i = found.first; i < events.size(); i++)
    {
        if (events[i].tick == tick && events[i].kind == EventKind::kPreset && parts.contains(events[i].part))
        {
            found.sent_at.push_back(i);
        }
    }

    return found;
}

// Rebuilds the events of tick `tick` in `events` (`found`) after a change of the presets that the tick's preset calls
// `calls` send: `was` before the change and `now` after it (PlayPresetCalls). The events at `found.sent_at` are those
// that `was` lists. A call that sends an event now and sent none before gets one directly before its note-on. Without
// the note-on, the event goes before the next call's event or note-on, or at the end of the tick. A call that sent an
// event keeps its place, with the preset that it sends now, or without the event if it sends none now.
void RebuildTick(std::vector<TrackEvent>& events, uint32_t tick, const TickPresets& found,
                 const std::vector<PresetCall>& calls, const std::vector<std::optional<int>>& was,
                 const std::vector<std::optional<int>>& now)
{
    // Where each call's event stands, or else the note-on of its note.
    const auto note_on_of = [&](const PresetCall& call) -> std::optional<std::size_t>
    {
        for (std::size_t i = found.first; i < events.size(); i++)
        {
            if (events[i].tick == tick && events[i].kind == EventKind::kNoteOn && events[i].note == call.note &&
                events[i].part == call.part)
            {
                return i;
            }
        }

        return std::nullopt;
    };
    std::vector<std::optional<std::size_t>> anchors(calls.size());
    for (std::size_t c = 0, k = 0; c < calls.size(); c++)
    {
        if (was[c])
        {
            anchors[c] = found.sent_at[k++];
        }
        else if (calls[c].from < 0)
        {
            anchors[c] = note_on_of(calls[c]);
        }
    }

    // The events that the calls add, at the index that each goes before, and the new preset of each kept event.
    std::vector<std::pair<std::size_t, TrackEvent>> added;
    std::map<std::size_t, std::optional<int>> kept;
    for (std::size_t c = 0; c < calls.size(); c++)
    {
        if (was[c])
        {
            kept[*anchors[c]] = now[c];
            continue;
        }
        if (!now[c])
        {
            continue;
        }

        std::size_t at = events.size();
        for (std::size_t later = c; later < calls.size(); later++)
        {
            if (anchors[later])
            {
                at = *anchors[later];
                break;
            }
        }
        TrackEvent e;
        e.tick = tick;
        e.kind = EventKind::kPreset;
        e.preset = static_cast<uint32_t>(*now[c]);
        e.part = calls[c].part;
        added.emplace_back(at, e);
    }

    std::ranges::stable_sort(added, {}, &std::pair<std::size_t, TrackEvent>::first);

    // The tick's events again, with the added events, without the events that no call sends now.
    std::vector<TrackEvent> rebuilt;
    for (std::size_t i = found.first, next = 0; i <= events.size(); i++)
    {
        for (; next < added.size() && added[next].first == i; next++)
        {
            rebuilt.push_back(added[next].second);
        }
        if (i == events.size())
        {
            break;
        }

        const auto sent = kept.find(i);
        if (sent == kept.end())
        {
            rebuilt.push_back(events[i]);
        }
        else if (sent->second)
        {
            rebuilt.push_back(events[i]);
            rebuilt.back().preset = static_cast<uint32_t>(*sent->second);
        }
    }
    events.erase(events.begin() + static_cast<std::ptrdiff_t>(found.first), events.end());
    events.insert(events.end(), rebuilt.begin(), rebuilt.end());
}

} // namespace

bool IsSetting(EventKind kind)
{
    switch (kind)
    {
    case EventKind::kNoteOn:
    case EventKind::kNoteOff:
    case EventKind::kPreset:
    case EventKind::kSoundOff:
        return false;
    default:
        return true;
    }
}

Recorder::Recorder(const RecorderOptions& options) : options_(options)
{
}

const RecorderOptions& Recorder::Options() const
{
    return options_;
}

void Recorder::Emit(Performance& perf, const TrackOutput& output, uint32_t tick, TrackEvent e, int part) const
{
    e.tick = tick;
    e.part = PartOf(output, part);
    std::vector<TrackEvent>& events = perf.tracks[output.midi_track];
    if (!IsSetting(e.kind) || e.after != 0)
    {
        events.push_back(e);
        return;
    }

    // The place of the setting: before the events at the end of the tick that it goes before.
    auto in_tick = [&](std::vector<TrackEvent>::iterator it)
    {
        return it != events.begin() && std::prev(it)->tick == tick;
    };
    auto goes_before = [&](const TrackEvent& later)
    {
        if (options_.settings_before_all_events)
        {
            return !IsSetting(later.kind) && later.kind != EventKind::kSoundOff;
        }

        return later.after == 0 && (later.kind == EventKind::kNoteOn || later.kind == EventKind::kPreset);
    };
    auto at = events.end();
    while (in_tick(at) && goes_before(*std::prev(at)))
    {
        --at;
    }

    // An earlier value of the same setting in the tick is replaced.
    for (auto it = at; in_tick(it); --it)
    {
        TrackEvent& earlier = *std::prev(it);
        if (!options_.replace_anywhere_in_tick && !IsSetting(earlier.kind))
        {
            break;
        }

        if (earlier.kind == e.kind && earlier.part == e.part &&
            (!options_.replace_anywhere_in_tick || earlier.after == 0))
        {
            earlier = e;
            return;
        }
    }

    events.insert(at, e);
}

bool Recorder::SendSetting(Performance& perf, TrackOutput& output, uint32_t tick, EventKind kind, uint8_t value,
                           int part) const
{
    const uint8_t on = PartOf(output, part);
    if (!StoreSent(output, on, kind, value))
    {
        return false;
    }

    TrackEvent e;
    e.kind = kind;
    e.value = value;
    Emit(perf, output, tick, e, on);

    return true;
}

bool Recorder::SendPreset(Performance& perf, TrackOutput& output, uint32_t tick, uint32_t preset) const
{
    LogPresetCall(output, tick, {.part = output.part, .preset = preset, .note = next_note_});
    if (!StoreSent(output, output.part, EventKind::kPreset, static_cast<int>(preset)))
    {
        return false;
    }

    TrackEvent e;
    e.kind = EventKind::kPreset;
    e.preset = preset;
    Emit(perf, output, tick, e);

    return true;
}

bool Recorder::ChangeNotePreset(Performance& perf, TrackOutput& output, uint32_t tick, uint8_t part, uint32_t note,
                                uint32_t preset) const
{
    // The note's last SendPreset in the tick.
    std::vector<PresetCall>& calls = output.preset_calls;
    const auto of_note = [part, note](const PresetCall& call)
    {
        return call.from < 0 && call.part == part && call.note == note;
    };
    const auto changed = std::find_if(calls.rbegin(), calls.rend(), of_note);
    if (output.preset_tick != tick || changed == calls.rend())
    {
        return false;
    }

    // The preset events of the tick on the parts of the calls. The calls sent them in their order.
    std::vector<TrackEvent>& events = perf.tracks[output.midi_track];
    const TickPresets found = FindTickPresets(events, tick, output.presets_before);
    std::map<uint8_t, std::optional<int>> presets = output.presets_before;
    const std::vector<std::optional<int>> was = PlayPresetCalls(calls, presets, options_.resend_on_switch);
    if (static_cast<std::size_t>(std::ranges::count_if(was, [](const auto& sent) { return sent.has_value(); })) !=
        found.sent_at.size())
    {
        return false;
    }

    // The calls played again with the note's new preset, and the tick's events rebuilt from them.
    changed->preset = preset;
    presets = output.presets_before;
    const std::vector<std::optional<int>> now = PlayPresetCalls(calls, presets, options_.resend_on_switch);
    RebuildTick(events, tick, found, calls, was, now);

    // The preset of each part after the calls of the tick.
    for (const auto& [at, last] : presets)
    {
        if (last)
        {
            output.sent[{at, EventKind::kPreset}] = *last;
        }
        else
        {
            output.sent.erase({at, EventKind::kPreset});
        }
    }

    return true;
}

bool Recorder::SendPitch(Performance& perf, TrackOutput& output, uint32_t tick, float semitones, int part,
                         double after) const
{
    // The last pitch of the part: 0 without an entry, and unknown with an empty one. A pitch is recorded when the last
    // one is unknown, when it has moved by more than the tolerance, and when it returns to exactly 0.
    const uint8_t on = PartOf(output, part);
    const auto sent = output.pitch.find(on);
    const std::optional<float> last = sent == output.pitch.end() ? std::optional<float>(0.0f) : sent->second;
    if (last)
    {
        const bool moved = std::fabs(semitones - *last) > options_.pitch_tolerance;
        const bool back_to_zero = semitones == 0.0f && *last != 0.0f;
        if (!moved && !back_to_zero)
        {
            return false;
        }
    }

    output.pitch[on] = semitones;
    TrackEvent e;
    e.kind = EventKind::kPitch;
    e.semitones = semitones;
    e.after = after;
    Emit(perf, output, tick, e, on);

    return true;
}

void Recorder::SwitchTo(Performance& perf, TrackOutput& output, uint32_t tick, uint8_t part)
{
    const uint8_t old = output.part;
    LogPresetCall(output, tick, {.part = part, .from = old});
    output.part = part;
    part_switches_.emplace_back(tick, output.midi_track, part);
    MarkUsed(output.midi_track, part);
    if (!options_.resend_on_switch)
    {
        std::erase_if(output.sent, [part](const auto& sent) { return sent.first.first == part; });
        output.pitch[part] = std::nullopt;
        return;
    }

    // The values of the old part are sent in the order of their kinds, then its pitch.
    std::vector<std::pair<EventKind, int>> values;
    for (const auto& [key, value] : output.sent)
    {
        if (key.first == old)
        {
            values.emplace_back(key.second, value);
        }
    }

    for (const auto& [kind, value] : values)
    {
        output.sent[{part, kind}] = value;
        TrackEvent e;
        e.kind = kind;
        if (kind == EventKind::kPreset)
        {
            e.preset = static_cast<uint32_t>(value);
        }
        else
        {
            e.value = static_cast<uint8_t>(value);
        }
        Emit(perf, output, tick, e);
    }

    const auto pitch = output.pitch.find(old);
    if (pitch != output.pitch.end() && pitch->second)
    {
        output.pitch[part] = pitch->second;
        TrackEvent e;
        e.kind = EventKind::kPitch;
        e.semitones = *pitch->second;
        Emit(perf, output, tick, e);
    }
}

void Recorder::MarkUsed(uint8_t midi_track, uint8_t part)
{
    parts_used_[midi_track] = std::max<uint8_t>(parts_used_[midi_track], static_cast<uint8_t>(part + 1));
}

uint32_t Recorder::NextNote() const
{
    return next_note_;
}

uint32_t Recorder::NoteOn(Performance& perf, const TrackOutput& output, uint32_t tick, uint8_t key, uint8_t velocity)
{
    TrackEvent e;
    e.kind = EventKind::kNoteOn;
    e.key = key;
    e.value = velocity;
    e.note = next_note_++;
    Emit(perf, output, tick, e);
    MarkUsed(output.midi_track, output.part);

    return e.note;
}

void Recorder::NoteOff(Performance& perf, uint8_t midi_track, uint32_t tick, uint8_t part, uint8_t key, uint32_t note,
                       double after) const
{
    TrackEvent e;
    e.tick = tick;
    e.kind = EventKind::kNoteOff;
    e.key = key;
    e.note = note;
    e.part = part;
    e.after = after;
    perf.tracks[midi_track].push_back(e);
}

void Recorder::SetTempo(Performance& perf, uint32_t tick, double bpm) const
{
    if (bpm <= 0.0)
    {
        return;
    }

    if (!perf.tempo.empty() && perf.tempo.back().tick == tick)
    {
        perf.tempo.back().bpm = bpm;
    }
    else if (perf.tempo.empty() || perf.tempo.back().bpm != bpm)
    {
        perf.tempo.push_back({tick, bpm});
    }
}

void Recorder::RecordFrameStart(Performance& perf, std::span<const double> tick_times, uint32_t tick,
                                double start) const
{
    // The last tick at or before the start, and the fraction of the way to the tick after it.
    std::size_t k = tick_times.empty() ? 0 : tick_times.size() - 1;
    while (k > 0 && tick_times[k] > start)
    {
        k--;
    }

    double place = static_cast<double>(k);
    if (k + 1 < tick_times.size() && tick_times[k + 1] > tick_times[k])
    {
        place += (start - tick_times[k]) / (tick_times[k + 1] - tick_times[k]);
    }
    if (options_.frame_ticks_from_zero)
    {
        place = std::max(place, 0.0);
    }
    perf.frame_ticks.push_back(std::min(place, static_cast<double>(tick)));
}

void Recorder::SetPartLimits(const std::array<uint8_t, kTracks>& limits)
{
    part_limits_ = limits;
}

const std::array<uint8_t, kTracks>& Recorder::PartsUsed() const
{
    return parts_used_;
}

const std::vector<PartSwitch>& Recorder::PartSwitches() const
{
    return part_switches_;
}

uint8_t Recorder::Expression(double level) const
{
    return static_cast<uint8_t>(
        std::clamp(static_cast<int>(std::lround(level * level_scale_)), 0, detail::kMaxDataByte));
}

void Recorder::SetLevelScale(double scale)
{
    level_scale_ = scale;
}

void Recorder::RaiseLevelPeak(double level)
{
    level_peak_ = std::max(level_peak_, level);
}

double Recorder::LevelPeak() const
{
    return level_peak_;
}

void Recorder::Approximate(const std::string& what)
{
    approximations_[what]++;
}

const std::map<std::string, uint32_t>& Recorder::Approximations() const
{
    return approximations_;
}

void Recorder::Warn(const std::string& text)
{
    warnings_.push_back(text);
}

const std::vector<std::string>& Recorder::Warnings() const
{
    return warnings_;
}

std::set<uint32_t> CutAt(Performance& perf, uint32_t end_tick)
{
    std::set<uint32_t> cut;
    for (std::vector<TrackEvent>& events : perf.tracks)
    {
        // A note-on with id 0 is no note (Emit). Such a note-on cuts no other event.
        std::set<uint32_t> late;
        for (const TrackEvent& e : events)
        {
            if (e.kind == EventKind::kNoteOn && e.note != 0 && e.tick >= end_tick)
            {
                late.insert(e.note);
            }
        }

        std::erase_if(events, [&](const TrackEvent& e) { return e.tick > end_tick || late.contains(e.note); });
        cut.insert(late.begin(), late.end());
    }

    return cut;
}

void ClampNoteOffs(Performance& perf, uint32_t end_tick)
{
    for (std::vector<TrackEvent>& events : perf.tracks)
    {
        for (TrackEvent& e : events)
        {
            if (e.kind == EventKind::kNoteOff && e.tick > end_tick)
            {
                e.tick = end_tick;
            }
        }
    }
}

bool StartsNote(const Performance& perf, uint32_t tick)
{
    const auto starts = [tick](const TrackEvent& e)
    {
        return e.kind == EventKind::kNoteOn && e.tick >= tick;
    };
    const auto any_starts = [&starts](const std::vector<TrackEvent>& events)
    {
        return std::ranges::any_of(events, starts);
    };

    return std::ranges::any_of(perf.tracks, any_starts);
}

void EndAt(Performance& perf, uint32_t end_tick)
{
    EndPassAt(perf, end_tick);
    std::erase_if(perf.tempo, [end_tick](const Performance::Tempo& t) { return t.tick > end_tick; });

    // The first reverb time counts from tick 0, whatever its tick.
    if (!perf.reverb_times.empty())
    {
        const auto late = std::remove_if(perf.reverb_times.begin() + 1, perf.reverb_times.end(),
                                         [end_tick](const Performance::ReverbTime& t) { return t.tick > end_tick; });
        perf.reverb_times.erase(late, perf.reverb_times.end());
    }
}

} // namespace seqlib::midi
