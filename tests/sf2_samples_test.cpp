// SPDX-License-Identifier: MIT

// Tests of seqlib/sf2/samples.h: the samples that a prepared wave becomes, their names, loops and links, the limit on
// the samples of a SoundFont, and the loop of a sample unrolled in place.

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "helpers.h"
#include "seqlib/loop.h"
#include "seqlib/sf2/samples.h"
#include "test.h"

namespace
{

namespace sf2 = seqlib::sf2;

seqlib::PreparedWave Wave(std::size_t channels, std::size_t length, bool loop)
{
    seqlib::PreparedWave w;
    for (std::size_t c = 0; c < channels; c++)
    {
        w.channels.emplace_back(length, static_cast<int16_t>(c + 1));
    }
    w.loop = loop;
    if (loop)
    {
        w.loop_start = 8;
        w.loop_end = 40;
    }

    return w;
}

SEQLIB_TEST(sf2_samples, MonoWave)
{
    sf2::SoundFont sf;

    const std::vector<uint16_t> ids = sf2::AddSamples(sf, Wave(1, 3, false), "tone", 32000, 60);

    SEQLIB_REQUIRE(ids == std::vector<uint16_t>{0} && sf.samples.size() == 1);
    const sf2::Sample& s = sf.samples[0];
    SEQLIB_CHECK(s.name == "tone" && s.type == sf2::kMono && s.link == 0);
    SEQLIB_CHECK(s.sample_rate == 32000 && s.original_key == 60 && s.data == std::vector<int16_t>(3, 1));
    // A wave that doesn't loop: loop points around all its data.
    SEQLIB_CHECK(s.loop_start == 0 && s.loop_end == 3);
}

SEQLIB_TEST(sf2_samples, OneSampleKeepsNoLoopPoints)
{
    sf2::SoundFont sf;

    sf2::AddSamples(sf, Wave(1, 1, false), "short", 22050, 72);

    SEQLIB_REQUIRE(sf.samples.size() == 1);
    SEQLIB_CHECK(sf.samples[0].loop_start == 0 && sf.samples[0].loop_end == 0);
}

SEQLIB_TEST(sf2_samples, StereoWaveLinksItsPair)
{
    sf2::SoundFont sf;
    sf.samples.resize(2);

    // A third channel is left out.
    const std::vector<uint16_t> ids = sf2::AddSamples(sf, Wave(3, 64, true), "pair", 44100, 64);

    SEQLIB_REQUIRE(ids == (std::vector<uint16_t>{2, 3}) && sf.samples.size() == 4);
    const sf2::Sample& left = sf.samples[2];
    const sf2::Sample& right = sf.samples[3];
    SEQLIB_REQUIRE(!left.data.empty() && !right.data.empty());
    SEQLIB_CHECK(left.name == "pairL" && left.type == sf2::kLeft && left.link == 3 && left.data[0] == 1);
    SEQLIB_CHECK(right.name == "pairR" && right.type == sf2::kRight && right.link == 2 && right.data[0] == 2);
    SEQLIB_CHECK(left.loop_start == 8 && left.loop_end == 40 && right.loop_start == 8 && right.loop_end == 40);
    SEQLIB_CHECK(left.sample_rate == 44100 && right.original_key == 64);
}

SEQLIB_TEST(sf2_samples, NoChannelsAddNothing)
{
    sf2::SoundFont sf;

    SEQLIB_CHECK(sf2::AddSamples(sf, Wave(0, 0, false), "empty", 32000, 60).empty() && sf.samples.empty());
}

SEQLIB_TEST(sf2_samples, MoreThan65535SamplesThrow)
{
    sf2::SoundFont sf;
    sf.samples.resize(0xffff);
    const auto add_one_more = [&]
    {
        sf2::AddSamples(sf, Wave(1, 4, false), "one too many", 32000, 60);
    };

    const std::string error = seqlib::testing::ErrorOf<std::runtime_error>(add_one_more);

    SEQLIB_CHECK(error == "more than 65535 samples");
}

// A sample's loop unrolls to the points and bounds of the channel form of seqlib::UnrollLoop(), whose golden tests are
// in loop_test.cpp.
SEQLIB_TEST(sf2_samples, UnrollLoopMatchesTheChannelForm)
{
    struct Case
    {
        uint32_t loop_start, loop_end, min_start, min_before, min_length, after;
    };

    constexpr Case kCases[] = {
        {1, 3, 4, 0, 5, 3},
        {0, 5, 0, 0, sf2::kMinLoop, sf2::kLoopPadding},
        {10, 12, 0, 0, 0, sf2::kLoopPadding},
        {2, 40, sf2::kLoopPadding, 0, sf2::kMinLoop, 32},
        {4, 7, 0, 64, 64, 64},
    };
    for (const Case& c : kCases)
    {
        seqlib::Pcm pcm;
        pcm.loop = true;
        pcm.loop_start = c.loop_start;
        pcm.loop_end = c.loop_end;
        pcm.channels = {seqlib::test::Ramp(int(c.loop_end), 7, -100)};
        sf2::Sample s;
        s.data = pcm.channels[0];
        s.loop_start = c.loop_start;
        s.loop_end = c.loop_end;

        const seqlib::PreparedWave w = seqlib::UnrollLoop(pcm, c.min_start, c.min_before, c.min_length, c.after);
        sf2::UnrollLoop(s, c.min_start, c.min_before, c.min_length, c.after);

        seqlib::testing::SetContext("loop " + std::to_string(c.loop_start) + " to " + std::to_string(c.loop_end));
        SEQLIB_CHECK(s.data == w.channels[0] && s.loop_start == w.loop_start && s.loop_end == w.loop_end);
    }

    seqlib::testing::SetContext("");
}

// The points after a loop's end are left out: a looping sample never plays them.
SEQLIB_TEST(sf2_samples, UnrollLoopLeavesOutThePointsAfterTheLoop)
{
    sf2::Sample s;
    s.data = {10, 20, 30, 40, 50};
    s.loop_start = 1;
    s.loop_end = 3;

    sf2::UnrollLoop(s, 0, 0, 0, 2);

    SEQLIB_CHECK(s.data == (std::vector<int16_t>{10, 20, 30, 20, 30}));
    SEQLIB_CHECK(s.loop_start == 1 && s.loop_end == 3);
}

// A sample without a loop stays as it is, an empty one included.
SEQLIB_TEST(sf2_samples, UnrollLoopKeepsASampleWithoutALoop)
{
    sf2::Sample tone;
    tone.data = {1, 2, 3};
    sf2::Sample empty;

    sf2::UnrollLoop(tone, 8, 8, 32, 8);
    sf2::UnrollLoop(empty, 8, 8, 32, 8);

    SEQLIB_CHECK(tone.data == (std::vector<int16_t>{1, 2, 3}) && tone.loop_start == 0 && tone.loop_end == 0);
    SEQLIB_CHECK(empty.data.empty() && empty.loop_start == 0 && empty.loop_end == 0);
}

} // namespace
