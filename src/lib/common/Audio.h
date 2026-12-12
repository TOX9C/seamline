/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace deskflow::audio {

// One packet is exactly 10 ms of stereo, little-endian signed 16-bit PCM.
// The packet boundary supplies the size, so no peer-supplied length is allocated.
constexpr uint32_t kMaxFrames = 480;
constexpr uint32_t kFrameBytes = 4;
constexpr unsigned kWindow = 6;

inline uint32_t sampleRate(uint32_t bytes)
{
  return bytes == 441 * kFrameBytes ? 44100 : bytes == 480 * kFrameBytes ? 48000 : 0;
}

struct Packet
{
  std::array<uint8_t, kMaxFrames * kFrameBytes> data{};
  uint32_t size = 0;
};

// Single producer on the Core Audio thread, single consumer on the protocol
// thread. Never allocate, block or touch the socket from the audio callback.
class CaptureBuffer
{
public:
  void push(const float *left, const float *right, unsigned stride, unsigned frames, unsigned packetFrames)
  {
    if (packetFrames != 441 && packetFrames != 480)
      return;
    auto index = m_write.load(std::memory_order_relaxed);
    for (unsigned i = 0; i < frames; ++i) {
      auto &packet = m_packets[index];
      encode(packet, left[i * stride]);
      encode(packet, right[i * stride]);
      if (packet.size >= packetFrames * kFrameBytes) {
        const auto next = (index + 1) % m_packets.size();
        if (next == m_read.load(std::memory_order_acquire)) {
          packet.size = 0;
        } else {
          m_packets[next].size = 0;
          index = next;
          m_write.store(next, std::memory_order_release);
        }
      }
    }
  }

  bool pop(Packet &packet)
  {
    const auto index = m_read.load(std::memory_order_relaxed);
    if (index == m_write.load(std::memory_order_acquire))
      return false;
    packet = m_packets[index];
    m_read.store((index + 1) % m_packets.size(), std::memory_order_release);
    return true;
  }

private:
  static void encode(Packet &packet, float value)
  {
    const auto sample = static_cast<int16_t>(std::isfinite(value) ? std::clamp(value * 32768.f, -32768.f, 32767.f) : 0);
    packet.data[packet.size++] = static_cast<uint8_t>(sample);
    packet.data[packet.size++] = static_cast<uint8_t>(static_cast<uint16_t>(sample) >> 8);
  }

  std::array<Packet, kWindow + 1> m_packets{};
  std::atomic<size_t> m_read{0};
  std::atomic<size_t> m_write{0};
};

} // namespace deskflow::audio
