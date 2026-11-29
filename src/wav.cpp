// SPDX-License-Identifier: MIT

// The writer of WAV files (see wav.h).

#include "seqlib/wav.h"

#include <cstddef>
#include <limits>
#include <stdexcept>

#include "bytes.h"
#include "wav_format.h"

namespace seqlib
{

using detail::AppendFourcc;
using detail::AppendLe16;
using detail::AppendLe32;
using detail::kExtensibleFormatSize;
using detail::kExtensionSize;
using detail::kFormatExtensible;
using detail::kFormatPcm;
using detail::kPcmFormatSize;
using detail::kSubtypePcm;

namespace
{

// The unity note in the smpl chunk when a sample has none: middle C.
constexpr uint32_t kUnityNote = 60;

// The size of a smpl chunk with one loop: its header up to the first loop, and the loop. A loop is an identifier, a
// type, the first sample, the last sample, a fraction and a number of plays.
constexpr uint32_t kSamplerSize = 36 + 24;

// The most channels that a file of 16-bit samples can have. The fmt chunk stores the size of a block in 16 bits.
constexpr std::size_t kMaxChannels = 32767;

// The size of a block of a file of 16-bit samples: one sample of each of `channels` channels.
uint16_t BlockSize(uint16_t channels)
{
    return static_cast<uint16_t>(channels * 2);
}

// The size of the fmt chunk in a file of `channels` channels. More than two channels use the extensible form.
uint32_t FormatSize(uint16_t channels)
{
    return channels > 2 ? kExtensibleFormatSize : kPcmFormatSize;
}

// The bytes in the RIFF chunk before the samples of a file of `channels` channels: the form type, the fmt chunk and the
// header of the data chunk.
uint32_t HeaderSize(uint16_t channels)
{
    return 4 + 8 + FormatSize(channels) + 8;
}

// Appends the header of the RIFF chunk, the fmt chunk and the header of the data chunk of a 16-bit PCM file of
// `channels` channels at `rate` samples per second. The samples occupy `data_size` bytes. Chunks of `after` bytes
// follow them.
void AppendHeaders(std::vector<uint8_t>& out, uint16_t channels, uint32_t rate, uint32_t data_size, uint32_t after)
{
    AppendFourcc(out, "RIFF");
    AppendLe32(out, HeaderSize(channels) + data_size + after);
    AppendFourcc(out, "WAVE");

    // A block contains one sample of each channel. A channel mask of 0 assigns no speaker to any channel.
    const uint16_t block = BlockSize(channels);
    const bool extensible = channels > 2;
    AppendFourcc(out, "fmt ");
    AppendLe32(out, FormatSize(channels));
    AppendLe16(out, extensible ? kFormatExtensible : kFormatPcm);
    AppendLe16(out, channels);
    AppendLe32(out, rate);
    AppendLe32(out, rate * block); // bytes a second
    AppendLe16(out, block);
    AppendLe16(out, 16); // bits a sample
    if (extensible)
    {
        AppendLe16(out, kExtensionSize);
        AppendLe16(out, 16); // valid bits a sample
        AppendLe32(out, 0);
        out.insert(out.end(), kSubtypePcm.begin(), kSubtypePcm.end());
    }

    AppendFourcc(out, "data");
    AppendLe32(out, data_size);
}

// Appends a smpl chunk for samples at `rate` samples per second: the sample period in nanoseconds, the unity note, and
// one loop. The loop plays forward from `loop_start` to the sample before `loop_end`, and repeats without end. The end
// of a loop in the chunk is the last sample that the loop plays.
void AppendSampler(std::vector<uint8_t>& out, uint32_t rate, uint32_t loop_start, uint32_t loop_end)
{
    AppendFourcc(out, "smpl");
    AppendLe32(out, kSamplerSize);
    AppendLe32(out, 0); // manufacturer
    AppendLe32(out, 0); // product
    AppendLe32(out, rate == 0 ? 0 : static_cast<uint32_t>((1000000000ull + rate / 2) / rate));
    AppendLe32(out, kUnityNote);
    AppendLe32(out, 0); // pitch fraction
    AppendLe32(out, 0); // SMPTE format
    AppendLe32(out, 0); // SMPTE offset
    AppendLe32(out, 1); // loops
    AppendLe32(out, 0); // sampler data
    AppendLe32(out, 0); // the identifier of the loop
    AppendLe32(out, 0); // forward
    AppendLe32(out, loop_start);
    AppendLe32(out, loop_end - 1);
    AppendLe32(out, 0); // fraction
    AppendLe32(out, 0); // plays without end
}

} // namespace

std::vector<uint8_t> WavFile(std::span<const int16_t> samples, uint32_t rate)
{
    const uint32_t data_size = static_cast<uint32_t>(samples.size() * BlockSize(1));
    std::vector<uint8_t> out;
    out.reserve(8 + HeaderSize(1) + data_size);
    AppendHeaders(out, 1, rate, data_size, 0);
    for (int16_t v : samples)
    {
        AppendLe16(out, static_cast<uint16_t>(v));
    }

    return out;
}

std::vector<uint8_t> WavFile(const Pcm& pcm, uint32_t rate)
{
    // The channels and the loop.
    if (pcm.channels.empty() || pcm.channels.size() > kMaxChannels)
    {
        throw std::invalid_argument("a WAV file holds 1 to 32,767 channels");
    }
    const std::size_t frames = pcm.channels[0].size();
    for (const std::vector<int16_t>& channel : pcm.channels)
    {
        if (channel.size() != frames)
        {
            throw std::invalid_argument("the channels of a WAV file have the same length");
        }
    }
    if (pcm.loop && (pcm.loop_start >= pcm.loop_end || pcm.loop_end > frames))
    {
        throw std::invalid_argument("a WAV file's loop lies within its samples");
    }

    // The chunk sizes. A block contains one sample of each channel. `headers` counts the bytes in the RIFF chunk other
    // than the samples.
    const auto channels = static_cast<uint16_t>(pcm.channels.size());
    const uint16_t block = BlockSize(channels);
    const uint32_t sampler_size = pcm.loop ? 8 + kSamplerSize : 0;
    const uint32_t headers = HeaderSize(channels) + sampler_size;
    if (frames > (std::numeric_limits<uint32_t>::max() - headers) / block)
    {
        throw std::invalid_argument("the samples don't fit in a RIFF file");
    }
    const auto data_size = static_cast<uint32_t>(frames * block);

    std::vector<uint8_t> out;
    out.reserve(8 + headers + data_size);
    AppendHeaders(out, channels, rate, data_size, sampler_size);
    for (std::size_t frame = 0; frame < frames; frame++)
    {
        for (const std::vector<int16_t>& channel : pcm.channels)
        {
            AppendLe16(out, static_cast<uint16_t>(channel[frame]));
        }
    }

    if (pcm.loop)
    {
        AppendSampler(out, rate, pcm.loop_start, pcm.loop_end);
    }

    return out;
}

} // namespace seqlib
