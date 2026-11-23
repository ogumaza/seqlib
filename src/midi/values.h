// SPDX-License-Identifier: MIT

// The limits of the values in MIDI data bytes, for the builder, the reader, the recorder and the performance writer,
// and the data bytes of a pitch wheel value. The header is private and isn't installed.

#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace seqlib::detail
{

// The largest data byte. A byte above it is a status byte.
constexpr int kMaxDataByte = 127;

// The pitch wheel: the value that bends nothing, and the largest value. The wheel has 8192 steps below the centre but
// only 8191 above it.
constexpr int kPitchWheelCentre = 8192;
constexpr int kPitchWheelMax = 16383;

// The two data bytes of a pitch bend message that sets the wheel to `value`, clamped to 0 to kPitchWheelMax: the low 7
// bits, then the high 7 bits.
inline std::array<uint8_t, 2> PitchWheelBytes(int64_t value)
{
    const int64_t clamped = std::clamp<int64_t>(value, 0, kPitchWheelMax);
    return {static_cast<uint8_t>(clamped & 0x7F), static_cast<uint8_t>(clamped >> 7)};
}

} // namespace seqlib::detail
