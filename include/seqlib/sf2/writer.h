// SPDX-License-Identifier: MIT

// SoundFont 2.01 writer.

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "seqlib/sf2/soundfont.h"

namespace seqlib::sf2
{

struct WriteOptions
{
    // Sorts the presets by bank, then by program. Presets with the same bank and program keep their order. Without
    // this, the presets go in the order given.
    bool sort_presets = false;

    // Writes 46 zero points even when there are no samples. FluidSynth rejects a SoundFont with no sample data.
    bool pad_empty_sample_data = true;
};

// The most records of each kind in a list of zones. A SoundFont writes the zones of its presets in one list and the
// zones of its instruments in another. Each list numbers its zones, generators and modulators with 16 bits, and ends
// with a terminal record of each.
inline constexpr std::size_t kMaxZoneRecords = 0xffff;

// The records that some zones take in a list of zones: one for each zone, generator and modulator.
struct ZoneRecords
{
    std::size_t zones = 0;
    std::size_t generators = 0;
    std::size_t modulators = 0;

    // Adds the records of `zone_list`.
    void Add(const std::vector<Zone>& zone_list);

    // Whether a list holds these records: at most kMaxZoneRecords of each kind.
    bool Fits() const;
};

// Whether Write can write `sf`: the zones of its presets fit in one list, and the zones of its instruments in another
// (ZoneRecords).
bool FitsWriteLimits(const SoundFont& sf);

// Serialises a SoundFont. Writes ifil (2.01), isng, an empty INAM if `sf.info` has none, and then `sf.info`. Orders the
// generators of each zone as required: key range, velocity range, the other generators in the order given, then sample
// or instrument. Appends 46 zero points after each sample. Throws std::runtime_error if there are more than 65,535
// zones, generators or modulators (FitsWriteLimits), and std::invalid_argument if the ID of an INFO field doesn't have
// four characters.
std::vector<uint8_t> Write(const SoundFont& sf, const WriteOptions& options = {});

} // namespace seqlib::sf2
