// SPDX-License-Identifier: MIT

// The format tags, the fmt chunk sizes and the PCM subtype GUID of WAV files, for the writer. The header is private and
// isn't installed.

#pragma once

#include <array>
#include <cstdint>

namespace seqlib::detail
{

// WAVE_FORMAT_PCM and WAVE_FORMAT_EXTENSIBLE.
constexpr uint16_t kFormatPcm = 1;
constexpr uint16_t kFormatExtensible = 0xFFFE;

// The sizes of the two forms of the fmt chunk, and of the extension of the extensible form.
constexpr uint32_t kPcmFormatSize = 16;
constexpr uint16_t kExtensionSize = 22;
constexpr uint32_t kExtensibleFormatSize = kPcmFormatSize + 2 + kExtensionSize;

// KSDATAFORMAT_SUBTYPE_PCM, the GUID 00000001-0000-0010-8000-00AA00389B71, in the byte order of a WAV file.
constexpr std::array<uint8_t, 16> kSubtypePcm = {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
                                                 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71};

} // namespace seqlib::detail
