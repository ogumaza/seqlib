# seqlib

seqlib is a C++20 library for MIDI, SoundFont 2 and SFZ files. It turns a performance, the notes and controllers that a
sequence player plays on each of its tracks, into a Standard MIDI File. The library also writes SoundFont 2 banks from
samples, instruments and presets.

seqlib depends on nothing but the C++ standard library.

## What it does

- **MIDI encoding** (`seqlib/midi/encoder.h`): variable-length quantities, header and track chunks, and a track
  encoder for events in time order. `UniversalRealTime` gives the bytes of a Universal Real Time message, and
  `SysExEvent` the event that stores a system exclusive message. A gap too long for one delta time is split with empty
  text events. The namespaces `status` and `meta` name the status bytes and the types of meta events.
- **Performance to MIDI** (`seqlib/midi/performance.h`, `seqlib/midi/performance_writer.h`): `WriteMidi` writes a format
  1 file from a `Performance` of up to 16 tracks. It assigns a MIDI channel to each track, and puts notes with other
  settings on another part with another channel. Overlapping notes of one key go on extra channels (layers) while
  channels last. General MIDI's drum channel is used last. `WriteMidi` sets the pitch bend range of each track to the
  largest bend that the track plays. It writes loop markers (`loopStart` and `loopEnd`, and CC111 at the start of the
  loop). Events can be timed to the frames of a player, between the ticks of the sequence. `kTracks`, `kKeys` and
  `kProgramsPerBank` are the numbers of tracks, of keys and of programs in a bank. `DefaultTrackName` gives the name
  of a track that has none. `MarksLoop` tests whether a loop gets markers.
- **Recording a performance** (`seqlib/midi/recorder.h`): a `Recorder` that puts the notes, settings, presets, pitch and
  tempo of a sequence player on the tracks of a `Performance`, at the ticks of the sequence and between them. A setting
  goes before the note-ons at the end of its tick. Only a change is recorded. A track can switch its new notes to
  another part. Options cover the rules in which sequence players record differently, such as whether a switch sends the
  settings of the old part to the new part. `StopPart` cuts a note with a sound off where nothing else sounds on its
  part. `ChangeNotePreset` gives a recorded note another preset after its tick, and leaves the tick's events as a
  recording that sent that preset from the start.
- **MIDI file building** (`seqlib/midi/builder.h`): tracks whose events can be added in any order. At one tick, events
  sort by step and then by kind. A track can be retimed. `LevelsToControllers` turns left and right levels into pan and
  expression, and `kLoudestCentred` gives the level that a SoundFont player then plays. `PitchWheelValue` turns a
  fraction of the bend range into the value of a pitch bend.
- **Reverb time** (`seqlib/midi/reverb.h`): the Reverb Type and Reverb Time messages of General MIDI 2. A `Performance`
  can list the times of its reverb, and `WriteMidi` writes them. `TrackBuilder::ReverbTimes` adds them to a track. If a
  loop ends with another time than it starts with, the time of the start comes again there. `MeasureReverbTime` gives
  the time of an effect from its response to an impulse: the decay of its low range, around 250 Hz.
  `EnergyDecayTime` gives the time of any decay of energy. Both give no time if the last tenth of the response contains
  too much of its energy. `reverb.h` lists what else they give no time for, and what they can't detect.
- **MIDI controllers** (`seqlib/midi/controllers.h`): the numbers of the controllers that the builder and the
  performance writer send.
- **SoundFont 2 writing** (`seqlib/sf2/soundfont.h`, `seqlib/sf2/writer.h`): samples, instruments, presets, zones,
  generators and modulators, with stereo links, INFO fields in the order given, and the 46 zero points that the
  format requires after each sample. `FitsWriteLimits` says whether a SoundFont stays within the format's limits: at
  most 65,535 zones, generators and modulators in the zones of its presets, and as many in the zones of its
  instruments. `ZoneRecords` counts them for some zones.
- **SoundFont presets** (`seqlib/sf2/presets.h`): the zone that plays a sample over a range of keys and velocities, an
  instrument with a preset that plays it, preset names by bank and program, and the copies of presets that MIDI channel
  10 plays from bank 128.
- **SoundFont samples** (`seqlib/sf2/samples.h`): the samples that a prepared wave becomes, mono or a linked stereo
  pair, with loop points. `UnrollLoop` unrolls the loop of a sample in place. `kLoopPadding` and `kMinLoop` give the
  format's 8/32/8 rule on loops.
- **SoundFont units** (`seqlib/sf2/units.h`): timecents, the frequency of an LFO in absolute cents, a square-root pan
  law converted to the SoundFont pan law, a sustain level as sustainVolEnv, and an attenuation and a pan in the form
  that a zone stores them. `AbsoluteCents` converts a frequency to absolute cents without the limits of the LFO
  generators. `Cc10Position` gives the pan at which `kCc10ToPan` places a value of CC10. The header also gives the
  ranges of the envelope generators, the largest attenuation and the fall of the decay and the release of a volume
  envelope.
- **Envelope falls** (`seqlib/envelope_fall.h`): the fit of a fall in volume to a SoundFont or SFZ decay or release,
  which falls in a straight line of decibels. A straight line of amplitude to silence gets a stage with its energy, so
  that a note keeps its loudness. Another fall to silence gets a hold and a decay by least squares, or a release by the
  time of its first 14 dB. `LineCrossingRate` gives that release for a straight line. The falls are straight lines of
  amplitude between points, or levels sampled at a fixed step.
- **SoundFont modulator sources** (`seqlib/sf2/sources.h`): the concave and convex curves, and the value of a source by
  its direction, its polarity and its curve type. `soundfont.h` gives the negative concave velocity source and the
  default modulator from the velocity to the attenuation.
- **SFZ text** (`seqlib/sfz/text.h`): numbers, controller curves and comments.
- **SFZ opcodes** (`seqlib/sfz/opcodes.h`): the tuning, volume, amplitude envelope, velocity curve and loop of a region,
  and the fall of the decay and the release of an amplitude envelope.
- **SFZ track files** (`seqlib/sfz/track_file.h`): the SFZ files of a sequence, one for each track that has a MIDI
  channel. `TrackFiles` writes the parts of each file that don't depend on the instrument model, such as the pan curve.
  A hook adds the rest: other controller curves, opcodes and the regions of each preset. A program that writes track
  files itself can use `ControlHeader` and `GlobalHeader` for the `<control>` and `<global>` headers.
- **PCM** (`seqlib/pcm.h`): 16-bit channels of the same length, with a loop. The WAV writer and the loop functions use
  it.
- **WAV files** (`seqlib/wav.h`): a writer of 16-bit PCM with any number of channels, and a loop in a `smpl` chunk.
- **Loops** (`seqlib/loop.h`): the loop of a sample unrolled to meet the requirements of SoundFont players and sfizz.
  Playback stays the same.
- **File names** (`seqlib/file_name.h`): names that are valid on Windows, macOS and Linux, with rules for trailing dots
  and Windows device names.
- **Reading and checking** (`seqlib/midi/reader.h`, `seqlib/sf2/reader.h`): the tracks and events of a MIDI file, with
  its notes, track names, markers and bends, and the chunks and records of a SoundFont, with the generators and
  modulators of each instrument zone. `AsNoteEvent` decodes a note-on or a note-off, and `ReadVlq` a variable-length
  quantity. `seqlib::midi::Problems` lists the problems in a MIDI file, such as a note that never ends.
  `seqlib::sf2::Check` lists the problems in the structure of a SoundFont, such as a broken stereo link or a loop
  without its padding. Each check has a few rules that are stricter than the specification of its format. `Problems`
  reports running status, for example. The `seqlib_check` program runs both checks on the files it's given.

Writers return the bytes of a file, and readers accept them. Your program reads and writes the files.

## Levels and pans in SoundFonts

The SoundFont format was made for the E-mu chips of Creative's Sound Blaster cards. Those chips depart from the
SoundFont 2.04 specification on two points. FluidSynth, BASSMIDI and most other SoundFont synthesizers depart in the
same way. seqlib writes both values for those synthesizers:

- **Attenuation.** The specification attenuates a note by the full value of the initialAttenuation generator. The
  synthesizers apply 0.4 of it. seqlib therefore writes 2.5 times the attenuation in the generator, up to its limit of
  1440 cB. The synthesizers play that limit as 576 cB. A modulator without a source contains any attenuation beyond 576
  cB. FluidSynth applies that modulator from version 2.4.5. BASSMIDI and earlier versions of FluidSynth ignore it. A
  synthesizer that follows the specification plays every attenuated zone too quietly. `ToZoneAttenuation`
  (`seqlib/sf2/units.h`) returns the value of the generator and the modulator. `RegionZone` (`seqlib/sf2/presets.h`)
  writes both.
- **Pan.** The specification sets the amount of the default modulator from CC10 to pan to 1000 tenths of a percent. The
  synthesizers play it at 500. CC10 then pans from -50 % at 0 to nearly 50 % at 127. `kCc10ToPan`
  (`seqlib/sf2/soundfont.h`) is that modulator with an amount of 500. In the global zone of an instrument, it replaces
  the default modulator. A synthesizer that follows the specification then pans as the others do.
  `kGlobalZoneModulators` contains `kCc10ToPan` and the modulators that turn off the velocity filter and set the full
  range of the pitch wheel.

A zone's pan can also pass the range of the pan generator, -500 to 500, so that the zone and CC10 add up to a pan
that neither gives alone. `ToZonePan` (`seqlib/sf2/units.h`) puts the pan up to that range in the generator, and the
rest in a modulator without a source. A synthesizer adds both to CC10's pan and limits the sum to the range.
FluidSynth applies the modulator from version 2.4.5. BASSMIDI and earlier versions of FluidSynth ignore it.
`RegionZone` writes both.

## Building

seqlib supports macOS on Apple Silicon and Windows x64 built with clang-cl. Other platforms and compilers aren't
supported. You need CMake 3.20 or later and a C++20 compiler:

- **Windows x64**: Visual Studio 2022 with the "Desktop development with C++" workload and its "C++ Clang tools for
  Windows" component. The workload includes CMake. Configure with `cmake -S . -B build -A x64 -T ClangCL` in place of
  the first command below.
- **macOS on Apple Silicon**: the Xcode command line tools (`xcode-select --install`) and CMake (for example `brew
  install cmake`).

Then:

```
cmake -S . -B build
cmake --build build --config Release
ctest --test-dir build -C Release
```

The tests use synthetic files only.

These options are on when seqlib is the project you build, and off when another project includes it:

- `SEQLIB_BUILD_TESTS`: the tests, one CTest test for each module. With the tools, a test of `seqlib_check` too.
- `SEQLIB_BUILD_TOOLS`: `seqlib_check`.
- `SEQLIB_INSTALL`: the install rules and the CMake package for `find_package`.

`seqlib_check` checks MIDI and SoundFont files. It reads each file it's given, prints the problems it finds, and
exits with status 1 if it found any:

```
seqlib_check song.mid bank.sf2
```

## Using it

seqlib is a CMake package with the target `seqlib::seqlib`. Add it in any of three ways:

```cmake
# A copy in your source tree, such as a Git submodule:
add_subdirectory(externals/seqlib)

# Or fetched at configure time:
include(FetchContent)
FetchContent_Declare(seqlib GIT_REPOSITORY <the URL of the seqlib repository> GIT_TAG <a commit or tag>)
FetchContent_MakeAvailable(seqlib)

# Or installed with `cmake --install build`:
find_package(seqlib 2.0 REQUIRED)

target_link_libraries(your_program PRIVATE seqlib::seqlib)
```

seqlib computes some values in floating point. For results that are the same on both platforms, it builds without FMA
contraction. Link `seqlib::reproducible_fp` to build your sources the same way.

`seqlib::testing` contains the checks that the unit tests of seqlib and of programs that use seqlib share. Its header is
`seqlib/testing/check.h`. A failed check is reported and counted. The test goes on after it. A failed `SEQLIB_REQUIRE`
or `SEQLIB_REQUIRE_EQ` returns from the function that contains it instead. `SEQLIB_CHECK_EQ` compares two whole numbers
by their values, or two texts, and reports both on a failure. Link `seqlib::testing` to your tests only.
`Capture` runs a function with the state of the checks set aside, and returns what the checks wrote and counted. A test
of a runner built on the checks can use it. `ErrorOf` returns the message of the exception that a function throws, and
`Throws` returns whether it throws one.

A small example:

```cpp
#include "seqlib/midi/performance_writer.h"

seqlib::midi::Performance perf;
perf.timebase = 48;
perf.tempo = {{0, 120.0}};
perf.tracks[0] = {
    {.tick = 0, .kind = seqlib::midi::EventKind::kNoteOn, .key = 60, .value = 100, .note = 1},
    {.tick = 48, .kind = seqlib::midi::EventKind::kNoteOff, .key = 60, .note = 1},
};
perf.end_tick = 96;

seqlib::midi::MidiReport report;
const std::vector<uint8_t> file = seqlib::midi::WriteMidi(perf, "Example", report);
```

A SoundFont with one sample, one instrument and one preset, checked after it's written:

```cpp
#include "seqlib/sf2/reader.h"
#include "seqlib/sf2/writer.h"

namespace sf2 = seqlib::sf2;

sf2::SoundFont sf;
sf.info = {{"INAM", "Example"}, {"ISFT", "my program"}};

sf2::Sample sample;
sample.name = "Sine";
sample.sample_rate = 32000;
sample.data.assign(64, 0); // 16-bit PCM
sf.samples = {sample};

sf2::Instrument instrument;
instrument.name = "Sine";
instrument.zones = {{{sf2::Generator::Value(sf2::kSampleId, 0)}, {}}};
sf.instruments = {instrument};

sf2::Preset preset;
preset.name = "Sine";
preset.zones = {{{sf2::Generator::Value(sf2::kInstrument, 0)}, {}}};
sf.presets = {preset};

const std::vector<uint8_t> bank = sf2::Write(sf);
for (const std::string& problem : sf2::Check(bank))
{
    std::printf("%s\n", problem.c_str());
}
```

## Versions

seqlib uses semantic version numbers. The version file of the CMake package accepts any 2.x release for
`find_package(seqlib 2.0)`.

## Credits

- [MIDI 1.0 Detailed Specification](https://midi.org/midi-1-0-core-specifications) and
  [Standard MIDI Files](https://midi.org/standard-midi-files-specification), by the MIDI Association
- [General MIDI 2](https://midi.org/general-midi-2), by the MIDI Association
- RP-036, the default pan curve, by the MIDI Association
- SoundFont 2.04 specification, by E-mu Systems
- [SFZ Format](https://sfzformat.com/), the documentation of the SFZ opcodes
- [Audio EQ Cookbook](https://www.w3.org/TR/audio-eq-cookbook/), by Robert Bristow-Johnson
- [FluidSynth](https://www.fluidsynth.org/), by Peter Hanappe and the FluidSynth developers (reference only, no code
  used)

## Licence

seqlib is released under the MIT licence. See `LICENSE`.
