/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/AudioPlayback.h"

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
    if (waveOutOpen(&m_output, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(&completed), 0, CALLBACK_FUNCTION) !=
        MMSYSERR_NOERROR)
      return false;
    if (waveOutPause(m_output) != MMSYSERR_NOERROR)
      return false;
    for (auto &slot : m_slots) {
      slot.header.lpData = reinterpret_cast<LPSTR>(slot.packet.data.data());
      slot.header.dwBufferLength = rate / 100 * kFrameBytes;
      slot.header.dwUser = reinterpret_cast<DWORD_PTR>(&slot);
      if (waveOutPrepareHeader(m_output, &slot.header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
        return false;
    }
    return true;
  }

  bool play(const Packet &packet) override
  {
    auto &slot = m_slots[m_index];
    if (slot.busy.load(std::memory_order_acquire))
      return true; // Drop late packets rather than blocking input.
    if (slot.header.dwBufferLength != packet.size)
      return false;
    slot.packet = packet;
    slot.busy.store(true, std::memory_order_release);
    if (waveOutWrite(m_output, &slot.header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
      return false;
    m_index = (m_index + 1) % m_slots.size();
    // Prime three packets so normal LAN jitter doesn't immediately underrun.
    if (m_priming > 0 && --m_priming == 0)
      return waveOutRestart(m_output) == MMSYSERR_NOERROR;
    return true;
  }

private:
  struct Slot
  {
    Packet packet{};
    WAVEHDR header{};
    std::atomic<bool> busy{false};
  };

  static void CALLBACK completed(HWAVEOUT, UINT message, DWORD_PTR, DWORD_PTR data, DWORD_PTR)
  {
    if (message == WOM_DONE) {
      auto *header = reinterpret_cast<WAVEHDR *>(data);
      reinterpret_cast<Slot *>(header->dwUser)->busy.store(false, std::memory_order_release);
    }
  }

  HWAVEOUT m_output = nullptr;
  std::array<Slot, kWindow> m_slots{};
  size_t m_index = 0;
  unsigned m_priming = 3;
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
