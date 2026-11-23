// SPDX-License-Identifier: MIT

// Uses seqlib from another project: builds a MIDI file in memory and reads its notes back.

#include <cstdint>
#include <vector>

#include "seqlib/midi/builder.h"
#include "seqlib/midi/reader.h"
#include "seqlib/testing/check.h"

int main()
{
    seqlib::midi::FileBuilder builder(480);
    seqlib::midi::TrackBuilder& track = builder.AddTrack();
    track.Name("Package test");
    track.NoteOn(0, 2, 60, 100);
    track.NoteOff(480, 2, 60);

    const std::vector<uint8_t> bytes = builder.Encode();
    const seqlib::midi::File file = seqlib::midi::Read(bytes);
    const std::vector<seqlib::midi::Note> notes = seqlib::midi::Notes(file);

    const seqlib::midi::Note kExpected = {.track = 0, .channel = 2, .key = 60, .velocity = 100, .on = 0, .off = 480};
    SEQLIB_CHECK(seqlib::midi::Problems(bytes).empty());
    SEQLIB_CHECK(notes == std::vector<seqlib::midi::Note>({kExpected}));

    return seqlib::testing::Summary("package");
}
