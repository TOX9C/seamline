/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/AudioPlayback.h"

#include <AudioToolbox/AudioToolbox.h>

namespace deskflow::audio {
namespace {

class MacPlayback final : public Playback
{
public:
  ~MacPlayback() override
  {
    if (m_output)
      AudioQueueDispose(m_output, true);
  }

  bool open(uint32_t rate)
  {
    AudioStreamBasicDescription format{};
    format.mSampleRate = rate;
    format.mFormatID = kAudioFormatLinearPCM;
    format.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked;
    format.mBytesPerPacket = format.mBytesPerFrame = kFrameBytes;
    format.mFramesPerPacket = 1;
    format.mChannelsPerFrame = 2;
    format.mBitsPerChannel = 16;
    if (AudioQueueNewOutput(&format, completed, nullptr, nullptr, nullptr, 0, &m_output) != noErr)
      return false;
    m_size = rate / 100 * kFrameBytes;
    for (auto &slot : m_slots) {
      if (AudioQueueAllocateBuffer(m_output, m_size, &slot.buffer) != noErr)
        return false;
      slot.buffer->mUserData = &slot;
    }
    return true;
  }

  bool play(const Packet &packet) override
  {
    auto &slot = m_slots[m_index];
    if (packet.size != m_size)
      return false;
    if (slot.busy.load(std::memory_order_acquire))
      return true;
    std::memcpy(slot.buffer->mAudioData, packet.data.data(), packet.size);
    slot.buffer->mAudioDataByteSize = packet.size;
    slot.busy.store(true, std::memory_order_release);
    if (AudioQueueEnqueueBuffer(m_output, slot.buffer, 0, nullptr) != noErr)
      return false;
    m_index = (m_index + 1) % m_slots.size();
    if (m_priming > 0 && --m_priming == 0)
      return AudioQueueStart(m_output, nullptr) == noErr;
    return true;
  }

private:
  struct Slot
  {
    AudioQueueBufferRef buffer = nullptr;
    std::atomic<bool> busy{false};
  };

  static void completed(void *, AudioQueueRef, AudioQueueBufferRef buffer)
  {
    static_cast<Slot *>(buffer->mUserData)->busy.store(false, std::memory_order_release);
  }

  AudioQueueRef m_output = nullptr;
  uint32_t m_size = 0;
  std::array<Slot, kWindow> m_slots{};
  size_t m_index = 0;
  unsigned m_priming = 3;
};

} // namespace

std::unique_ptr<Playback> openPlayback(uint32_t rate)
{
  auto playback = std::make_unique<MacPlayback>();
  if (!playback->open(rate))
    return nullptr;
  return playback;
}

} // namespace deskflow::audio
