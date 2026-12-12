/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Audio.h"

#include <CoreAudio/CoreAudio.h>
#include <span>

namespace deskflow::audio {

struct TapLevel
{
  std::atomic<int> percent{100};
  float previous = -1;
};

// The aggregate can deliver stereo pairs, planar channels, or one interleaved
// buffer. All taps share a clock. Sum in float and clip only at PCM conversion.
inline bool
mixTaps(CaptureBuffer &output, const AudioBufferList &input, std::span<TapLevel> levels, unsigned packetFrames)
{
  unsigned channels = 0;
  unsigned frames = 0;
  for (unsigned b = 0; b < input.mNumberBuffers; ++b) {
    const auto &buffer = input.mBuffers[b];
    if (!buffer.mNumberChannels)
      return false;
    const auto count = buffer.mDataByteSize / sizeof(float) / buffer.mNumberChannels;
    if (buffer.mData) {
      if (!count || (frames && count != frames))
        return false;
      frames = static_cast<unsigned>(count);
    }
    channels += buffer.mNumberChannels;
  }
  if (!frames || channels != 2 * levels.size())
    return false;

  for (unsigned offset = 0; offset < frames; offset += kMaxFrames) {
    const auto count = std::min(kMaxFrames, frames - offset);
    std::array<float, kMaxFrames * 2> mixed{};
    unsigned channel = 0;
    float target = 1;
    for (unsigned b = 0; b < input.mNumberBuffers; ++b) {
      const auto &buffer = input.mBuffers[b];
      const auto *data = static_cast<const float *>(buffer.mData);
      for (unsigned c = 0; c < buffer.mNumberChannels; ++c, ++channel) {
        auto &level = levels[channel / 2];
        if (channel % 2 == 0) {
          target = level.percent.load(std::memory_order_relaxed) / 100.f;
          if (level.previous < 0)
            level.previous = target;
        }
        if (data) {
          const float step = (target - level.previous) / count;
          for (unsigned i = 0; i < count; ++i) {
            const float sample = data[(offset + i) * buffer.mNumberChannels + c];
            if (std::isfinite(sample))
              mixed[2 * i + channel % 2] += sample * (level.previous + (i + 1) * step);
          }
        }
        if (channel % 2)
          level.previous = target;
      }
    }
    output.push(mixed.data(), mixed.data() + 1, 2, count, packetFrames);
  }
  return true;
}
} // namespace deskflow::audio
