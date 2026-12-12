/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Audio.h"

#include <cmath>
#include <optional>

namespace deskflow::audio {

using AdjustedPacket = std::array<uint8_t, (kMaxFrames + 1) * kFrameBytes>;

// Stretch or shrink a packet by a frame at most and return its new size. The
// first and last frames stay put, so it still joins its neighbours smoothly.
inline uint32_t adjustLength(const Packet &packet, int frames, AdjustedPacket &output)
{
  if (frames == 0) {
    std::memcpy(output.data(), packet.data.data(), packet.size);
    return packet.size;
  }
  const int last = static_cast<int>(packet.size / kFrameBytes) - 1;
  const int outputLast = last + frames;
  const auto sample = [&](int frame, unsigned channel) {
    const auto *bytes = packet.data.data() + std::clamp(frame, 0, last) * kFrameBytes + 2 * channel;
    return static_cast<float>(static_cast<int16_t>(bytes[0] | (bytes[1] << 8)));
  };
  for (int i = 0; i <= outputLast; ++i) {
    const int frame = i * last / outputLast;
    const float t = static_cast<float>(i * last % outputLast) / static_cast<float>(outputLast);
    for (unsigned channel = 0; channel < 2; ++channel) {
      // Catmull-Rom keeps treble that linear interpolation would dull.
      const float a = sample(frame - 1, channel);
      const float b = sample(frame, channel);
      const float c = sample(frame + 1, channel);
      const float d = sample(frame + 2, channel);
      const float value = b + t / 2 * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
      const auto pcm = static_cast<uint16_t>(static_cast<int16_t>(std::lround(std::clamp(value, -32768.f, 32767.f))));
      auto *bytes = output.data() + i * kFrameBytes + 2 * channel;
      bytes[0] = static_cast<uint8_t>(pcm);
      bytes[1] = static_cast<uint8_t>(pcm >> 8);
    }
  }
  return (outputLast + 1) * kFrameBytes;
}

// waveOut owns each slot from submission until WOM_DONE. Only the protocol
// thread reserves slots. The driver callback just releases them.
class WindowsPlaybackQueue
{
public:
  // Start with 60 ms in hand and leave room for a full transport window
  // arriving together while Windows still owns the previous buffers.
  static constexpr unsigned kPrime = 6;
  static constexpr unsigned kCapacity = kPrime + kWindow;

  struct Submission
  {
    unsigned index;
    bool pauseBeforeWrite;
    bool startAfterWrite;
    int adjustFrames;
  };

  std::optional<Submission> reserve()
  {
    if (m_busy[m_index].load(std::memory_order_acquire))
      return std::nullopt;

    // The last submitted buffer finishes last. After a drain, rebuild the
    // cushion instead of playing each new packet as soon as it arrives.
    const auto last = (m_index + kCapacity - 1) % kCapacity;
    const bool drained = !m_busy[last].load(std::memory_order_acquire);
    if (drained) {
      m_priming = kPrime;
      m_average = kPrime;
      m_adjust = 0;
    }
    const bool start = m_priming && --m_priming == 0;
    if (!m_priming)
      correctDrift();
    const auto index = m_index;
    m_busy[index].store(true, std::memory_order_release);
    m_index = (m_index + 1) % kCapacity;
    return Submission{index, drained, start, m_adjust};
  }

  void complete(unsigned index)
  {
    m_busy[index].store(false, std::memory_order_release);
  }

private:
  // The sender and this output run on separate clocks, so the queue slowly
  // fills or empties. Watch its average, which delivery bursts barely move,
  // and bring it back one inaudible frame per packet instead of letting it
  // reach either end and lose a whole packet.
  void correctDrift()
  {
    const auto queued = std::ranges::count_if(m_busy, [](const auto &busy) { return busy.load(); });
    m_average += (static_cast<float>(queued) - m_average) / 256;
    if (m_average > kPrime + 1)
      m_adjust = -1;
    else if (m_average < kPrime - 2)
      m_adjust = 1;
    else if ((m_adjust < 0 && m_average <= kPrime) || (m_adjust > 0 && m_average >= kPrime - 1))
      m_adjust = 0;
  }

  std::array<std::atomic<bool>, kCapacity> m_busy{};
  unsigned m_index = 0;
  unsigned m_priming = 0;
  float m_average = kPrime;
  int m_adjust = 0;
};

} // namespace deskflow::audio
