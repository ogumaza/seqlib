// SPDX-License-Identifier: MIT

// The presets of a SoundFont: the zones of their instruments, the preset names, and the copies that MIDI channel 10
// plays.

#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "seqlib/sf2/soundfont.h"
#include "seqlib/sf2/units.h"

namespace seqlib::sf2
{

// The SoundFont bank that MIDI channel 10 plays (General MIDI's drums). Synths use this bank on channel 10 whatever
// bank the channel selects.
inline constexpr uint16_t kChannel10Bank = 128;

// Copies preset `index` of `sf` to bank kChannel10Bank with the same program, for MIDI channel 10. If a preset already
// has that bank and program, adds a warning to `warnings` and leaves `sf` as it is.
void AddChannel10Copy(SoundFont& sf, uint32_t index, std::vector<std::string>& warnings);

// Names presets by bank and program ("b1 p5"), or by program alone ("p5") without `bank_prefix`. `banks_and_programs`
// contains the bank and the program of each preset. They're 32-bit numbers, wider than the fields of Preset. The preset
// keys of a caller then convert to them without a cast. Presets that share a bank and program get a number after the
// name, in the order given: "p5 #1", "p5 #2".
std::vector<std::string> PresetNames(const std::vector<std::pair<uint32_t, uint32_t>>& banks_and_programs,
                                     bool bank_prefix);

// The generators of a zone that plays a sample over a range of keys and velocities, before RegionZone writes them.
struct ZoneValues
{
    std::pair<int, int> keys{0, 127};
    std::pair<int, int> velocities{0, 127};
    double attenuation = 0.0; // centibels, 0 to 1440, written in the form that ToZoneAttenuation (units.h) returns
    int pan = 0;              // in 0.1 % of a full pan, 0 at the centre: -500 is full left. Written as ToZonePan gives
    std::optional<int> delay; // the delay of the volume envelope in timecents, if the zone has one

    // The volume envelope: times in timecents, and the sustain in centibels of attenuation.
    int attack = kShortestTimecents;
    int hold = kShortestTimecents;
    int decay = kShortestTimecents;
    int sustain = 0;
    int release = kShortestTimecents;

    int root_key = 60;
    int coarse_tune = 0;     // semitones. 0 is left out
    int fine_tune = 0;       // cents. 0 is left out
    bool loop = false;       // the sample loops (sampleModes 1)
    int exclusive_class = 0; // 0 is left out
    uint16_t sample = 0;
};

// The zone with the generators of `values`, in this order: the key and velocity ranges, the attenuation, the pan, the
// volume envelope, the root key, the tuning, the sample mode, the exclusive class and the sample. An attenuation or a
// pan beyond the range of its generator also adds a modulator to the zone (ToZoneAttenuation, ToZonePan). The modulator
// of the attenuation comes first.
Zone RegionZone(const ZoneValues& values);

// Adds `generators` to `zone` in their order, before the last generator of the zone. SoundFont requires the sample
// generator of a zone, or the instrument generator of a preset zone, to come last. A zone without generators gets them
// at its end.
void AddGenerators(Zone& zone, std::span<const Generator> generators);

// Adds generator `oper` with the signed amount `value` to `zone`, as AddGenerators does.
void AddGenerator(Zone& zone, uint16_t oper, int value);

// Returns a preset named `name` at `bank` and `program` with one zone, which names instrument `instrument`.
Preset InstrumentPreset(const std::string& name, uint16_t bank, uint16_t program, uint16_t instrument);

// Adds `instrument` to `sf`, and a preset named `name` that plays it, at bank index / 128 and program index % 128.
void AddInstrumentPreset(SoundFont& sf, uint32_t index, const std::string& name, Instrument instrument);

} // namespace seqlib::sf2
