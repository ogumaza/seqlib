// SPDX-License-Identifier: MIT

// The rules of the SoundFont 2 format that the writer and the reader follow: the size of the name in a record and the
// zero points after each sample. The 8/32/8 rule on loops is public, in seqlib/sf2/samples.h. The header is private and
// isn't installed.

#pragma once

#include <cstddef>
#include <cstdint>

namespace seqlib::detail
{

// The bytes of the name at the start of a preset, instrument or sample header: zero-padded, with a terminating zero.
constexpr std::size_t kNameSize = 20;

// The zero points that the SoundFont format requires after each sample.
constexpr uint32_t kZeroPoints = 46;

} // namespace seqlib::detail
