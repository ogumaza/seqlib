// SPDX-License-Identifier: MIT

// Tests of the reverb time of General MIDI 2: the messages against section 4.4 of the specification (RP-024), their
// places in a file, and the measures of a decay and of the reverb time of an effect against decays whose time is known.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "seqlib/midi/builder.h"
#include "seqlib/midi/encoder.h"
#include "seqlib/midi/performance_writer.h"
#include "seqlib/midi/reader.h"
#include "seqlib/midi/recorder.h"
#include "seqlib/midi/reverb.h"
#include "test.h"

namespace seqlib::test
{
namespace
{

using midi::EnergyDecayTime;
using midi::MeasureReverbTime;
using midi::Performance;
using midi::ReverbTimeFits;
using midi::ReverbTimeMessage;
using midi::ReverbTimeValue;
using midi::ReverbTypeMessage;

// Sample rate of the responses to an impulse.
constexpr double kRate = 32000.0;

// The text of an event in a conductor track: the tick, then the reverb type or time, the tempo in microseconds per
// quarter note, the text of a marker or the number of a controller. Empty for any other event. The bytes of a system
// exclusive event are F0, the length 0C, 7F, the device 7F, the sub-IDs 04 05, the sizes 01 01 01, the slot 01 01
// of the reverb, the parameter, the value and F7.
std::string Describe(const midi::Event& event)
{
    const std::vector<uint8_t>& b = event.bytes;
    const std::string tick = std::to_string(event.tick) + " ";
    if (b[0] == 0xF0 && b.size() == 14)
    {
        return tick + (b[11] == 0 ? "type " : "time ") + std::to_string(b[12]);
    }
    if (b[0] == 0xFF && b[1] == midi::meta::kTempo)
    {
        return tick + "tempo " + std::to_string(b[3] << 16 | b[4] << 8 | b[5]);
    }
    if (b[0] == 0xFF && b[1] == midi::meta::kMarker)
    {
        return tick + std::string(b.begin() + 3, b.end());
    }
    if ((b[0] & 0xF0) == 0xB0)
    {
        return tick + "cc" + std::to_string(b[1]);
    }

    return {};
}

// The events of a conductor track, one a line (Describe).
std::string Describe(const midi::Track& track)
{
    std::string text;
    for (const midi::Event& event : track.events)
    {
        const std::string line = Describe(event);
        text += line.empty() ? "" : line + "\n";
    }

    return text;
}

// The conductor track of `perf`, with one note in a track. A tick is a MIDI tick.
std::string Conductor(Performance perf)
{
    perf.timebase = 7680;
    perf.end_tick = 400;
    perf.tracks[0] = {{.tick = 0, .kind = midi::EventKind::kNoteOn, .key = 60, .value = 100, .note = 1},
                      {.tick = 10, .kind = midi::EventKind::kNoteOff, .key = 60, .note = 1}};
    midi::MidiReport report;

    return Describe(midi::Read(midi::WriteMidi(perf, "T", report)).tracks[0]);
}

// Returns the energy of `seconds` of a smooth decay that falls by 60 dB in `rt` seconds.
std::vector<double> Decay(double rt, double seconds)
{
    std::vector<double> energy;
    for (std::size_t i = 0; i < static_cast<std::size_t>(seconds * kRate); i++)
    {
        energy.push_back(std::pow(10.0, -6.0 * static_cast<double>(i) / kRate / rt));
    }

    return energy;
}

// Adds to `samples` a tone of `hertz` whose level falls by 60 dB in `rt` seconds, from `amplitude`.
void AddTone(std::vector<double>& samples, double hertz, double amplitude, double rt)
{
    for (std::size_t i = 0; i < samples.size(); i++)
    {
        const double t = static_cast<double>(i) / kRate;
        samples[i] += amplitude * std::pow(10.0, -3.0 * t / rt) * std::sin(2.0 * std::numbers::pi * hertz * t);
    }
}

// Returns the energy of `count` echoes, `delay` samples apart. Each has `gain` times the amplitude of the one before.
std::vector<double> Echoes(std::size_t delay, double gain, int count)
{
    std::vector<double> energy;
    for (int i = 0; i < count; i++)
    {
        energy.push_back(std::pow(gain, 2.0 * i));
        energy.resize(energy.size() + delay - 1, 0.0);
    }

    return energy;
}

// The default times of the types in section 4.4.2: 1.1 s is 44, 1.3 s is 50, 1.5 s is 56 and 1.8 s is 64. The formula
// there is val = ln(rt) / 0.025 + 40.
SEQLIB_TEST(midi_reverb, ValuesFollowTheSpecification)
{
    SEQLIB_CHECK_EQ(int{ReverbTimeValue(1.1)}, 44);
    SEQLIB_CHECK_EQ(int{ReverbTimeValue(1.3)}, 50);
    SEQLIB_CHECK_EQ(int{ReverbTimeValue(1.5)}, 56);
    SEQLIB_CHECK_EQ(int{ReverbTimeValue(1.8)}, 64);
    SEQLIB_CHECK_EQ(int{ReverbTimeValue(1.0)}, 40);

    for (int value = 0; value <= 127; value++)
    {
        SEQLIB_CHECK_EQ(int{ReverbTimeValue(std::exp((value - 40) * 0.025))}, value);
    }
}

// The value is rounded to the nearest: a time within half a step of a value is that value.
SEQLIB_TEST(midi_reverb, ValuesAreRoundedToTheNearest)
{
    SEQLIB_CHECK_EQ(int{ReverbTimeValue(std::exp((64 - 40 + 0.49) * 0.025))}, 64);
    SEQLIB_CHECK_EQ(int{ReverbTimeValue(std::exp((64 - 40 + 0.51) * 0.025))}, 65);
}

// A time fits up to half a step past the ends of the range: the values -0.5 and 127.5.
SEQLIB_TEST(midi_reverb, TimesFitHalfAStepPastTheEnds)
{
    const auto fits = [](double value)
    {
        return ReverbTimeFits(std::exp((value - 40.0) * 0.025));
    };

    SEQLIB_CHECK(!fits(-0.501));
    SEQLIB_CHECK(fits(-0.499));
    SEQLIB_CHECK(fits(127.499));
    SEQLIB_CHECK(!fits(127.501));
}

// A time outside the range gets the nearer end. Section 4.4.2 gives the range as 0.36 s to 9.0 s.
SEQLIB_TEST(midi_reverb, TimesOutsideTheRangeGetItsEnds)
{
    constexpr double kInfinity = std::numeric_limits<double>::infinity();
    constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
    const std::vector<double> kShort = {0.31, 0.0, -1.0, -kInfinity, kNan};
    const std::vector<double> kLong = {9.5, 1e9, kInfinity};

    for (const double seconds : kShort)
    {
        SEQLIB_CHECK_EQ(int{ReverbTimeValue(seconds)}, 0);
        SEQLIB_CHECK(!ReverbTimeFits(seconds));
    }
    for (const double seconds : kLong)
    {
        SEQLIB_CHECK_EQ(int{ReverbTimeValue(seconds)}, 127);
        SEQLIB_CHECK(!ReverbTimeFits(seconds));
    }

    SEQLIB_CHECK(ReverbTimeFits(0.37));
    SEQLIB_CHECK(ReverbTimeFits(1.0));
    SEQLIB_CHECK(ReverbTimeFits(8.8));
}

// Section 4.4: F0 7F <device ID> 04 05 01 01 01 01 01 [pp vv] F7, with the device 7F for every device, pp 0 for the
// type and 1 for the time. Large Hall is type 4.
SEQLIB_TEST(midi_reverb, MessagesFollowTheSpecification)
{
    const std::vector<uint8_t> type = ReverbTypeMessage(midi::kLargeHall);
    const std::vector<uint8_t> time = ReverbTimeMessage(1.8);

    SEQLIB_CHECK(type ==
                 std::vector<uint8_t>({0xF0, 0x7F, 0x7F, 0x04, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x04, 0xF7}));
    SEQLIB_CHECK(time ==
                 std::vector<uint8_t>({0xF0, 0x7F, 0x7F, 0x04, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x40, 0xF7}));
}

// The Controller Destination Setting of section 4.6: F0 7F <device ID> 09 <source> 0n [pp rr] F7.
SEQLIB_TEST(midi_reverb, UniversalRealTimeFramesAnyMessage)
{
    SEQLIB_CHECK(midi::UniversalRealTime(0x09, 0x01, {0x03, 0x02, 0x40}) ==
                 std::vector<uint8_t>({0xF0, 0x7F, 0x7F, 0x09, 0x01, 0x03, 0x02, 0x40, 0xF7}));
}

// A byte above 127 would end the message or start another one.
SEQLIB_TEST(midi_reverb, MessagesRefuseBytesAbove127)
{
    const auto refused = [](auto make)
    {
        return !seqlib::testing::ErrorOf<std::invalid_argument>(make).empty();
    };

    SEQLIB_CHECK(refused([] { ReverbTypeMessage(128); }));
    SEQLIB_CHECK(refused([] { midi::UniversalRealTime(0x80, 0x02, {}); }));
    SEQLIB_CHECK(refused([] { midi::UniversalRealTime(0x09, 0x80, {}); }));
    SEQLIB_CHECK(refused([] { midi::UniversalRealTime(0x09, 0x02, {0x00, 0xF7}); }));
    SEQLIB_CHECK(!refused([] { ReverbTypeMessage(127); }));
}

// The type comes once, before the first time, and a time comes again only with another value. Selecting a type sets the
// time to the default of the type (section 4.4.1).
SEQLIB_TEST(midi_reverb, WriterPutsTheTypeBeforeTheFirstTime)
{
    Performance perf;
    perf.tempo = {{0, 120.0}, {100, 60.0}, {200, 120.0}};
    perf.reverb_times = {{0, 1.8}, {100, 1.0}, {150, 1.1}, {160, 1.1}, {170, 1.101}, {300, 1.3}};

    SEQLIB_CHECK(Conductor(perf) ==
                 "0 tempo 500000\n0 type 4\n0 time 64\n"
                 "100 tempo 1000000\n100 time 40\n"
                 "150 time 44\n200 tempo 500000\n300 time 50\n");
}

SEQLIB_TEST(midi_reverb, WriterSendsNothingWithoutATime)
{
    Performance perf;
    perf.tempo = {{0, 120.0}};
    perf.loop = Performance::Loop{0, 300};

    SEQLIB_CHECK(Conductor(perf) == "0 loopStart\n0 cc111\n0 tempo 500000\n300 loopEnd\n");
}

// A loop with one time: both messages go before the marker. A pass of the loop then sends neither of them while notes
// sound. Section 4.4 asks for the messages at a time without sound, such as before the performance.
SEQLIB_TEST(midi_reverb, WriterKeepsMessagesOutOfALoopWithOneTime)
{
    Performance perf;
    perf.tempo = {{0, 120.0}};
    perf.reverb_times = {{0, 1.8}};
    perf.loop = Performance::Loop{0, 300};
    const std::string at_start = Conductor(perf);
    perf.loop = Performance::Loop{100, 300};
    const std::string later = Conductor(perf);
    perf.reverb_times = {{0, 1.8}, {100, 1.0}, {200, 1.8}, {250, 1.0}};
    const std::string back_at_the_end = Conductor(perf);

    SEQLIB_CHECK(at_start == "0 type 4\n0 time 64\n0 loopStart\n0 cc111\n0 tempo 500000\n300 loopEnd\n");
    SEQLIB_CHECK(later == "0 tempo 500000\n0 type 4\n0 time 64\n100 loopStart\n100 cc111\n300 loopEnd\n");
    SEQLIB_CHECK(back_at_the_end ==
                 "0 tempo 500000\n0 type 4\n0 time 64\n100 time 40\n100 loopStart\n100 cc111\n"
                 "200 time 64\n250 time 40\n300 loopEnd\n");
}

// A loop that ends under another time than it starts with: the start time comes again at the start, after the marker. A
// time on the last tick of the loop counts as the end too. The type doesn't come again.
SEQLIB_TEST(midi_reverb, WriterRepeatsTheStartTime)
{
    Performance perf;
    perf.tempo = {{0, 120.0}, {100, 60.0}};
    perf.reverb_times = {{0, 1.8}, {200, 1.0}};
    perf.loop = Performance::Loop{100, 300};
    const std::string inside = Conductor(perf);
    perf.reverb_times = {{0, 1.8}, {300, 1.0}, {350, 1.8}};
    const std::string on_the_end = Conductor(perf);
    perf.reverb_times = {{100, 1.8}, {200, 1.0}, {300, 1.8}};
    const std::string until_the_end = Conductor(perf);
    perf.reverb_times = {{0, 1.0}, {100, 1.8}, {200, 1.0}};
    const std::string on_the_start = Conductor(perf);

    SEQLIB_CHECK(inside ==
                 "0 tempo 500000\n0 type 4\n0 time 64\n100 loopStart\n100 cc111\n"
                 "100 tempo 1000000\n100 time 64\n200 time 40\n300 loopEnd\n");
    SEQLIB_CHECK(on_the_end ==
                 "0 tempo 500000\n0 type 4\n0 time 64\n100 loopStart\n100 cc111\n"
                 "100 tempo 1000000\n100 time 64\n300 time 40\n300 loopEnd\n350 time 64\n");
    SEQLIB_CHECK(until_the_end ==
                 "0 tempo 500000\n0 type 4\n0 time 64\n100 loopStart\n100 cc111\n"
                 "100 tempo 1000000\n100 time 64\n200 time 40\n300 time 64\n300 loopEnd\n");
    SEQLIB_CHECK(on_the_start ==
                 "0 tempo 500000\n0 type 4\n0 time 40\n100 time 64\n100 loopStart\n100 cc111\n"
                 "100 tempo 1000000\n100 time 64\n200 time 40\n300 loopEnd\n");
}

// No time to repeat: the only time comes inside the loop, the change comes after the loop, two times have one value,
// or the loop doesn't end after it starts.
SEQLIB_TEST(midi_reverb, WriterRepeatsNoOtherTime)
{
    const std::string kLoop = "100 loopStart\n100 cc111\n";
    Performance perf;
    perf.loop = Performance::Loop{100, 300};
    perf.reverb_times = {{200, 1.8}};
    const std::string first_inside = Conductor(perf);
    perf.reverb_times = {{0, 1.8}, {350, 1.0}};
    const std::string after_the_loop = Conductor(perf);
    perf.reverb_times = {{0, 1.8}, {200, 1.801}};
    const std::string same_value = Conductor(perf);
    perf.reverb_times = {{0, 1.8}, {200, 1.0}};
    perf.loop = Performance::Loop{300, 100};
    const std::string no_loop = Conductor(perf);
    perf.loop = Performance::Loop{200, 200};
    const std::string empty_loop = Conductor(perf);

    SEQLIB_CHECK(first_inside == "0 type 4\n0 time 64\n" + kLoop + "300 loopEnd\n");
    SEQLIB_CHECK(after_the_loop == "0 type 4\n0 time 64\n" + kLoop + "300 loopEnd\n350 time 40\n");
    SEQLIB_CHECK(same_value == "0 type 4\n0 time 64\n" + kLoop + "300 loopEnd\n");
    SEQLIB_CHECK(no_loop == "0 type 4\n0 time 64\n200 time 40\n");
    SEQLIB_CHECK(empty_loop == "0 type 4\n0 time 64\n200 time 40\n");
}

// The first time counts as a time at tick 0, before any note. It's therefore the time that the loop starts with, and it
// comes again there when the loop ends under another.
SEQLIB_TEST(midi_reverb, FirstTimeCountsFromTheStart)
{
    Performance perf;
    perf.reverb_times = {{200, 1.8}, {250, 1.0}};
    const std::string without_a_loop = Conductor(perf);
    perf.loop = Performance::Loop{100, 300};
    const std::string in_a_loop = Conductor(perf);

    perf.loop.reset();
    perf.reverb_times = {{500, 1.8}};
    midi::EndAt(perf, 400);
    const std::string after_the_end = Conductor(perf);

    SEQLIB_CHECK(without_a_loop == "0 type 4\n0 time 64\n250 time 40\n");
    SEQLIB_CHECK(in_a_loop == "0 type 4\n0 time 64\n100 loopStart\n100 cc111\n100 time 64\n250 time 40\n300 loopEnd\n");
    SEQLIB_CHECK(after_the_end == "0 type 4\n0 time 64\n");
}

// The builder puts the messages where the writer puts them, among the meta events of a conductor track. The time that
// comes again goes after CC111. A loop that ends before it starts repeats none.
SEQLIB_TEST(midi_reverb, BuilderPlacesTheMessagesAsTheWriterDoes)
{
    midi::FileBuilder file(7680);
    midi::TrackBuilder& conductor = file.AddTrack();
    conductor.Name("T");
    conductor.Tempo(0, 500000);
    conductor.ReverbTimes(std::vector<Performance::ReverbTime>{{0, 1.8}, {200, 1.0}}, Performance::Loop{100, 300});
    conductor.Meta(100, midi::meta::kMarker, "loopStart");
    conductor.Control(100, 0, 111, 0);
    conductor.Meta(300, midi::meta::kMarker, "loopEnd");
    midi::TrackBuilder& whole = file.AddTrack();
    whole.ReverbTimes(std::vector<Performance::ReverbTime>{{0, 1.8}}, Performance::Loop{0, 300});
    whole.Meta(0, midi::meta::kMarker, "loopStart");
    midi::TrackBuilder& none = file.AddTrack();
    none.ReverbTimes({}, std::nullopt);
    midi::TrackBuilder& no_loop = file.AddTrack();
    no_loop.ReverbTimes(std::vector<Performance::ReverbTime>{{0, 1.8}, {200, 1.0}}, Performance::Loop{300, 100});

    const midi::File actual = midi::Read(file.Encode());

    SEQLIB_CHECK(Describe(actual.tracks[0]) ==
                 "0 tempo 500000\n0 type 4\n0 time 64\n100 loopStart\n100 cc111\n"
                 "100 time 64\n200 time 40\n300 loopEnd\n");
    SEQLIB_CHECK(Describe(actual.tracks[1]) == "0 type 4\n0 time 64\n0 loopStart\n");
    SEQLIB_CHECK_EQ(actual.tracks[2].events.size(), 1u);
    SEQLIB_CHECK(Describe(actual.tracks[3]) == "0 type 4\n0 time 64\n200 time 40\n");
}

// A smooth decay has a straight Schroeder curve. It has the slope of the decay, whatever the level and the silence
// before it.
SEQLIB_TEST(midi_reverb, SmoothDecayGivesItsTime)
{
    for (const double rt : {0.3, 1.0, 3.0, 8.0})
    {
        std::vector<double> late(4000, 0.0);
        for (const double e : Decay(rt, 2.0 * rt))
        {
            late.push_back(1e6 * e);
        }

        SEQLIB_CHECK(std::fabs(EnergyDecayTime(Decay(rt, 2.0 * rt), kRate).value() - rt) < 1e-4 * rt);
        SEQLIB_CHECK(std::fabs(EnergyDecayTime(late, kRate).value() - rt) < 1e-4 * rt);
    }
}

// Only the curve from -5 to -35 dB counts. Here an early echo with half of the energy comes 0.3 s before the decay. The
// curve stays at -3 dB between them. A tail of 8 s starts 60 dB below the decay.
SEQLIB_TEST(midi_reverb, OnlyTheMiddleOfTheDecayCounts)
{
    const std::vector<double> decay = Decay(1.0, 4.0);
    const std::vector<double> tail = Decay(8.0, 4.0);
    std::vector<double> energy(static_cast<std::size_t>(0.3 * kRate), 0.0);
    for (std::size_t i = 0; i < decay.size(); i++)
    {
        energy[0] += decay[i];
        energy.push_back(decay[i] + 1e-6 * tail[i]);
    }

    const double time = EnergyDecayTime(energy, kRate).value();

    SEQLIB_CHECK(std::fabs(time - 1.0) < 1e-2);
}

// Echoes a fixed delay apart, each with a fixed gain, have a curve of steps as high as the gain in decibels. Their
// decay is that of the repeats: the height of a step in the delay. At a gain of 0.5, five steps are in the range, at
// 0.4 four and at 0.25 two.
SEQLIB_TEST(midi_reverb, EchoesGiveTheDecayOfTheirRepeats)
{
    const std::size_t kDelay = 5120;
    for (const double gain : {0.5, 0.4, 0.25})
    {
        const double repeats = 60.0 / (-20.0 * std::log10(gain) / 0.16);

        SEQLIB_CHECK(std::fabs(EnergyDecayTime(Echoes(kDelay, gain, 40), kRate).value() - repeats) < 1e-4 * repeats);
    }
}

// A single echo has no decay, and neither has silence. A step inside the range doesn't fall. Echoes over 17.5 dB apart
// have one step in the range.
SEQLIB_TEST(midi_reverb, NoDecayGivesZero)
{
    std::vector<double> two(2000, 0.0);
    two[0] = 1.0;
    two[1000] = 0.1;

    SEQLIB_CHECK(EnergyDecayTime({}, kRate).value() == 0.0);
    SEQLIB_CHECK(EnergyDecayTime(std::vector<double>(1000, 0.0), kRate).value() == 0.0);
    SEQLIB_CHECK(EnergyDecayTime(Echoes(5120, 0.5, 1), kRate).value() == 0.0);
    SEQLIB_CHECK(EnergyDecayTime(two, kRate).value() == 0.0);
    SEQLIB_CHECK(EnergyDecayTime(Echoes(5120, 0.1, 40), kRate).value() == 0.0);
}

// The levels from -5 to -35 dB span 1 dB or more in a decay. Two echoes 20 dB apart, with a little energy between them,
// have one step in the range, and it isn't quite flat.
SEQLIB_TEST(midi_reverb, NearlyFlatStepGivesZero)
{
    std::vector<double> energy(2000, 0.0);
    std::fill(energy.begin(), energy.begin() + 1000, 1e-13);
    energy[0] = 1.0;
    energy[1000] = 0.01;
    const auto with_span = [](double span_db)
    {
        // Steps at -20 dB and `span_db` lower.
        const double high = 0.01;
        const double low = high * std::pow(10.0, -span_db / 10.0);
        std::vector<double> steps(3000, 0.0);
        steps[0] = 1.0 - high;
        steps[1000] = high - low;
        steps[2000] = low;

        return EnergyDecayTime(steps, kRate).value();
    };

    SEQLIB_CHECK(EnergyDecayTime(energy, kRate).value() == 0.0);
    SEQLIB_CHECK(with_span(0.99) == 0.0);
    SEQLIB_CHECK(with_span(1.01) > 0.0);
}

// Energy that isn't finite has no time. The band-pass gives none at a rate of 500 Hz, where 250 Hz has no octave above
// it.
SEQLIB_TEST(midi_reverb, EnergyThatIsNotFiniteHasNoTime)
{
    const auto with = [](double value)
    {
        std::vector<double> samples(static_cast<std::size_t>(2.0 * kRate), 0.0);
        AddTone(samples, 250.0, 1.0, 1.0);
        samples[100] = value;

        return samples;
    };

    for (const double value : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
                               -std::numeric_limits<double>::infinity()})
    {
        SEQLIB_CHECK(!EnergyDecayTime(with(value), kRate));
        SEQLIB_CHECK(!MeasureReverbTime(std::vector<std::vector<double>>{with(value)}, kRate));
    }
    SEQLIB_CHECK(!EnergyDecayTime(std::vector<double>(1000, std::numeric_limits<double>::max()), kRate));
    SEQLIB_CHECK(!MeasureReverbTime(std::vector<std::vector<double>>{with(0.0)}, 500.0));
    SEQLIB_CHECK(MeasureReverbTime(std::vector<std::vector<double>>{with(0.0)}, kRate));
}

// A response that is cut before it has died away, or that has a floor, has no time. The last tenth of the samples then
// contains 10^-5.5 or more of the energy. The energy before the last tenth doesn't count.
SEQLIB_TEST(midi_reverb, ResponseThatDoesNotDieAwayHasNoTime)
{
    std::vector<double> with_floor = Decay(1.0, 3.0);
    for (double& e : with_floor)
    {
        e += 1e-5;
    }
    const auto with_last = [](std::size_t index, double level)
    {
        std::vector<double> energy(1000, 0.0);
        energy[0] = 1.0;
        energy[index] = level;

        return EnergyDecayTime(energy, kRate);
    };

    SEQLIB_CHECK(!EnergyDecayTime(Decay(1.0, 0.5), kRate));
    SEQLIB_CHECK(EnergyDecayTime(Decay(1.0, 1.0), kRate));
    SEQLIB_CHECK(!EnergyDecayTime(with_floor, kRate));
    SEQLIB_CHECK(!EnergyDecayTime(std::vector<double>(1000, 1.0), kRate));
    SEQLIB_CHECK(!with_last(950, std::pow(10.0, -5.45)));
    SEQLIB_CHECK(with_last(950, std::pow(10.0, -5.55)) == 0.0);
    SEQLIB_CHECK(!with_last(900, 1e-3));
    SEQLIB_CHECK(with_last(899, 1e-3) == 0.0);
}

// The same holds for the samples of a channel: a tone cut at half its time, and a steady one.
SEQLIB_TEST(midi_reverb, ChannelThatDoesNotDieAwayHasNoTime)
{
    std::vector<double> cut(static_cast<std::size_t>(0.5 * kRate), 0.0);
    AddTone(cut, 250.0, 1.0, 1.0);
    std::vector<double> steady(static_cast<std::size_t>(0.5 * kRate), 0.0);
    AddTone(steady, 250.0, 1.0, 1e6);

    SEQLIB_CHECK(!MeasureReverbTime(std::vector<std::vector<double>>{cut}, kRate));
    SEQLIB_CHECK(!MeasureReverbTime(std::vector<std::vector<double>>{steady}, kRate));
}

// The low range decides: with a low band of 3 s and a rest of 0.6 s, 33 dB louder, the time is 3 s.
SEQLIB_TEST(midi_reverb, ReverbTimeIsThatOfTheLowRange)
{
    std::vector<double> samples(static_cast<std::size_t>(6.0 * kRate), 0.0);
    AddTone(samples, 250.0, 0.03, 3.0);
    AddTone(samples, 3000.0, 1.0, 0.6);
    AddTone(samples, 6000.0, 1.0, 0.6);
    std::vector<double> energy;
    for (const double sample : samples)
    {
        energy.push_back(sample * sample);
    }

    const double time = MeasureReverbTime(std::vector<std::vector<double>>{samples}, kRate).value();

    SEQLIB_CHECK(std::fabs(time - 3.0) < 0.03);
    SEQLIB_CHECK(EnergyDecayTime(energy, kRate).value() < 2.0);
}

// The band is one octave around 250 Hz, by two passes of the band-pass of the Audio EQ Cookbook. Each pass has the gain
// 1 / sqrt(1 + Q^2 (t - 1/t)^2) at w, with t = tan(w/2) / tan(w0/2) and 1/Q = 2 sinh(ln(2)/2 x w0/sin(w0)), for a
// centre w0 in radians a sample. The energy of two tones in the band falls as the sum of their decays, weighed by the
// fourth power of the gain.
SEQLIB_TEST(midi_reverb, LowRangeIsTheOctaveAround250Hz)
{
    const double w0 = 2.0 * std::numbers::pi * 250.0 / kRate;
    const double q = 0.5 / std::sinh(std::numbers::ln2 / 2.0 * w0 / std::sin(w0));
    for (const double hertz : {125.0, 500.0})
    {
        const double t = std::tan(std::numbers::pi * hertz / kRate) / std::tan(w0 / 2.0);
        const double power = 1.0 / (1.0 + q * q * (t - 1.0 / t) * (t - 1.0 / t));
        std::vector<double> samples(static_cast<std::size_t>(6.0 * kRate), 0.0);
        AddTone(samples, 250.0, 1.0, 3.0);
        AddTone(samples, hertz, 100.0, 0.6);
        std::vector<double> energy;
        const std::vector<double> centre = Decay(3.0, 6.0);
        const std::vector<double> side = Decay(0.6, 6.0);
        for (std::size_t i = 0; i < centre.size(); i++)
        {
            energy.push_back(centre[i] + 1e4 * power * power * side[i]);
        }
        const double expected = EnergyDecayTime(energy, kRate).value();

        const double time = MeasureReverbTime(std::vector<std::vector<double>>{samples}, kRate).value();

        SEQLIB_CHECK(std::fabs(time - expected) < 0.02 * expected);
        SEQLIB_CHECK(expected < 2.5);
    }
}

// The energies of the channels add up. Here the channels have opposite signs, and one lasts longer.
SEQLIB_TEST(midi_reverb, ChannelsAddTheirEnergy)
{
    std::vector<double> left(static_cast<std::size_t>(4.0 * kRate), 0.0);
    AddTone(left, 250.0, 1.0, 2.0);
    std::vector<double> right = left;
    for (double& sample : right)
    {
        sample = -sample;
    }
    std::vector<double> other(static_cast<std::size_t>(1.0 * kRate), 0.0);
    AddTone(other, 250.0, 1.0, 0.5);
    other.resize(left.size(), 0.0);
    std::vector<double> energy;
    const std::vector<double> slow = Decay(2.0, 4.0);
    const std::vector<double> fast = Decay(0.5, 4.0);
    for (std::size_t i = 0; i < slow.size(); i++)
    {
        energy.push_back(slow[i] + fast[i]);
    }
    const double both = EnergyDecayTime(energy, kRate).value();

    SEQLIB_CHECK(std::fabs(MeasureReverbTime(std::vector<std::vector<double>>{left, right}, kRate).value() - 2.0) <
                 0.02);
    SEQLIB_CHECK(std::fabs(MeasureReverbTime(std::vector<std::vector<double>>{left, other}, kRate).value() - both) <
                 0.02 * both);
    SEQLIB_CHECK(std::fabs(MeasureReverbTime(std::vector<std::vector<double>>{other, left}, kRate).value() - both) <
                 0.02 * both);
}

// Channels of different lengths have no time. Here the shorter one is cut off long before it has died away. Its energy
// is small against that of the other, and it ends before the last tenth.
SEQLIB_TEST(midi_reverb, ChannelsOfDifferentLengthsHaveNoTime)
{
    std::minstd_rand generator;
    const auto noise = [&generator](double rt, double seconds)
    {
        std::vector<double> samples;
        for (const double energy : Decay(rt, seconds))
        {
            samples.push_back(std::sqrt(energy) * (generator() % 2 == 0 ? 1.0 : -1.0));
        }

        return samples;
    };
    const std::vector<double> whole = noise(1.0, 4.0);
    const std::vector<double> cut = noise(3.0, 0.25);

    SEQLIB_CHECK(!MeasureReverbTime(std::vector<std::vector<double>>{whole, cut}, kRate));
    SEQLIB_CHECK(!MeasureReverbTime(std::vector<std::vector<double>>{cut, whole}, kRate));
    SEQLIB_CHECK(!MeasureReverbTime(std::vector<std::vector<double>>{whole, {}}, kRate));
    SEQLIB_CHECK(MeasureReverbTime(std::vector<std::vector<double>>{whole, whole}, kRate));
}

// The response of an effect that repeats its input gives the decay of the repeats. Without a repeat, only the
// band-pass rings: a time below the range of the message. Silence gives 0.
SEQLIB_TEST(midi_reverb, EchoLinesGiveTheDecayOfTheirRepeats)
{
    for (const double gain : {0.5, 0.4, 0.25})
    {
        const double repeats = 60.0 / (-20.0 * std::log10(gain) / 0.16);
        std::vector<double> samples;
        for (int i = 0; i < 40; i++)
        {
            samples.push_back(std::pow(gain, i));
            samples.resize(samples.size() + 5119, 0.0);
        }

        const double time = MeasureReverbTime(std::vector<std::vector<double>>{samples}, kRate).value();

        SEQLIB_CHECK(std::fabs(time - repeats) < 0.01 * repeats);
    }

    std::vector<double> once(16000, 0.0);
    once[100] = 1.0;
    SEQLIB_CHECK(MeasureReverbTime(std::vector<std::vector<double>>{once}, kRate).value() < 0.1);
    SEQLIB_CHECK(MeasureReverbTime(std::vector<std::vector<double>>{std::vector<double>(100, 0.0)}, kRate).value() ==
                 0.0);
    SEQLIB_CHECK(MeasureReverbTime({}, kRate).value() == 0.0);
}

} // namespace
} // namespace seqlib::test
