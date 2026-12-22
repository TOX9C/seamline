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
// Packets in flight without an acknowledgement. Other traffic can delay the
// acknowledgements well past the playback buffer while audio still arrives on
// time, so allow 300 ms before treating the receiver as stalled.
constexpr unsigned kSendWindow = 30;
// Silent packets sent before system audio pauses, one second at 10 ms each.
constexpr unsigned kSilenceHold = 100;

inline uint32_t sampleRate(uint32_t bytes)
{
  return bytes == 441 * kFrameBytes ? 44100 : bytes == 480 * kFrameBytes ? 48000 : 0;
}

struct Packet
{
  std::array<uint8_t, kMaxFrames * kFrameBytes> data{};
  uint32_t size = 0;
};

inline bool isSilent(const Packet &packet)
{
  return std::all_of(packet.data.begin(), packet.data.begin() + packet.size, [](uint8_t byte) { return byte == 0; });
}

// Updated on the Qt thread, sampled once per packet on the protocol thread.
inline std::atomic<int> sendVolume{100};
inline std::atomic<int> playbackVolume{100};

// Scale both channels together. A short ramp keeps live changes from clicking.
// The first packet starts at the saved level, including when muted.
class Volume
{
public:
  void apply(Packet &packet, int percent)
  {
    if (packet.size > packet.data.size())
      return;
    const int target = std::clamp(percent, 0, 100);
    if (m_previous < 0)
      m_previous = target;
    if (target == 100 && m_previous == 100)
      return;

    const auto frames = packet.size / kFrameBytes;
    for (uint32_t frame = 0; frame < frames; ++frame) {
      const int gain = m_previous * static_cast<int>(frames - frame - 1) + target * static_cast<int>(frame + 1);
      for (unsigned channel = 0; channel < 2; ++channel) {
        auto *bytes = packet.data.data() + frame * kFrameBytes + 2 * channel;
        const int sample = static_cast<int16_t>(bytes[0] | (bytes[1] << 8));
        const auto scaled = static_cast<uint16_t>(sample * gain / (100 * static_cast<int>(frames)));
        bytes[0] = static_cast<uint8_t>(scaled);
        bytes[1] = static_cast<uint8_t>(scaled >> 8);
      }
    }
    m_previous = target;
  }

private:
  int m_previous = -1;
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
