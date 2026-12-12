/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/AudioPlayback.h"
#include "server/WindowsPlaybackQueue.h"

#include <windows.h>

#include <mmsystem.h>

namespace deskflow::audio {
namespace {

class WindowsPlayback final : public Playback
{
public:
  ~WindowsPlayback() override
  {
    if (m_output) {
      waveOutReset(m_output);
      for (auto &slot : m_slots) {
        if (slot.header.dwFlags & WHDR_PREPARED)
          waveOutUnprepareHeader(m_output, &slot.header, sizeof(WAVEHDR));
      }
      waveOutClose(m_output);
    }
  }

  bool open(uint32_t rate)
  {
    const WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, rate, rate * kFrameBytes, kFrameBytes, 16, 0};
    if (waveOutOpen(
            &m_output, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(&completed),
            reinterpret_cast<DWORD_PTR>(&m_queue), CALLBACK_FUNCTION
        ) != MMSYSERR_NOERROR)
      return false;
    m_packetSize = rate / 100 * kFrameBytes;
    for (unsigned i = 0; i < m_slots.size(); ++i) {
      auto &slot = m_slots[i];
      slot.header.lpData = reinterpret_cast<LPSTR>(slot.data.data());
      slot.header.dwBufferLength = m_packetSize + kFrameBytes; // Room for one added frame.
      slot.header.dwUser = i;
      if (waveOutPrepareHeader(m_output, &slot.header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
        return false;
    }
    return true;
  }

  bool play(const Packet &packet) override
  {
    if (packet.size != m_packetSize)
      return false;
    const auto submission = m_queue.reserve();
    if (!submission)
      return true; // Keep input responsive even if the audio device stalls.
    if (submission->pauseBeforeWrite && waveOutPause(m_output) != MMSYSERR_NOERROR)
      return false;
    auto &slot = m_slots[submission->index];
    slot.header.dwBufferLength = adjustLength(packet, submission->adjustFrames, slot.data);
    if (waveOutWrite(m_output, &slot.header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
      return false;
    return !submission->startAfterWrite || waveOutRestart(m_output) == MMSYSERR_NOERROR;
  }

private:
  struct Slot
  {
    AdjustedPacket data{};
    WAVEHDR header{};
  };

  static void CALLBACK completed(HWAVEOUT, UINT message, DWORD_PTR queue, DWORD_PTR data, DWORD_PTR)
  {
    if (message == WOM_DONE) {
      auto *header = reinterpret_cast<WAVEHDR *>(data);
      reinterpret_cast<WindowsPlaybackQueue *>(queue)->complete(static_cast<unsigned>(header->dwUser));
    }
  }

  HWAVEOUT m_output = nullptr;
  uint32_t m_packetSize = 0;
  WindowsPlaybackQueue m_queue;
  std::array<Slot, WindowsPlaybackQueue::kCapacity> m_slots{};
};

} // namespace

std::unique_ptr<Playback> openPlayback(uint32_t rate)
{
  auto playback = std::make_unique<WindowsPlayback>();
  if (!playback->open(rate))
    return nullptr;
  return playback;
}

} // namespace deskflow::audio
