// SPDX-License-Identifier: MIT

// The controllers that select the bank of a channel, for TrackBuilder::Bank and the performance writer. The header is
// private and isn't installed.

#pragma once

#include <array>
#include <cstdint>
#include <utility>

#include "seqlib/midi/controllers.h"

namespace seqlib::detail
{

// The two controllers and their values that select bank `bank`: bank select (CC0) with the low 7 bits of `bank`, then
// its LSB (CC32) with 0.
inline std::array<std::pair<uint8_t, uint8_t>, 2> BankSelectControllers(uint32_t bank)
{
    namespace cc = midi::cc;

    return {{
        {cc::kBankSelect, static_cast<uint8_t>(bank & 0x7F)},
        {cc::kBankSelectLsb, 0},
    }};
}

} // namespace seqlib::detail
