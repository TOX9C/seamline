/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Audio.h"

#include <optional>

namespace deskflow::audio {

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
  };

  std::optional<Submission> reserve()
  {
    if (m_busy[m_index].load(std::memory_order_acquire))
      return std::nullopt;

    // The last submitted buffer finishes last. After a drain, rebuild the
    // cushion instead of playing each new packet as soon as it arrives.
    const auto last = (m_index + kCapacity - 1) % kCapacity;
    const bool drained = !m_busy[last].load(std::memory_order_acquire);
    if (drained)
      m_priming = kPrime;
    const bool start = m_priming && --m_priming == 0;
    const auto index = m_index;
    m_busy[index].store(true, std::memory_order_release);
    m_index = (m_index + 1) % kCapacity;
    return Submission{index, drained, start};
  }

  void complete(unsigned index)
  {
    m_busy[index].store(false, std::memory_order_release);
  }

private:
  std::array<std::atomic<bool>, kCapacity> m_busy{};
  unsigned m_index = 0;
  unsigned m_priming = 0;
};

} // namespace deskflow::audio
