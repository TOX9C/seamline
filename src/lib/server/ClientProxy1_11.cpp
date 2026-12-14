/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/ClientProxy1_11.h"

#include "deskflow/PhysicalKeyboard.h"
#include "deskflow/ProtocolUtil.h"

#include <cstring>

ClientProxy1_11::ClientProxy1_11(
    const std::string &name, deskflow::IStream *stream, Server *server, IEventQueue *events,
    deskflow::audio::PlaybackFactory playback, bool allowPhysicalKeyboard
)
    : ClientProxy1_10(name, stream, server, events, std::move(playback)),
      m_allowed(allowPhysicalKeyboard)
{
}

bool ClientProxy1_11::usesPhysicalKeyboard() const
{
  return m_active;
}

bool ClientProxy1_11::parseHandshakeMessage(const uint8_t *code)
{
  if (std::memcmp(code, kMsgCPhysicalKeyboard, 4) == 0) {
    m_requested = true;
    return true;
  }
  return ClientProxy1_10::parseHandshakeMessage(code);
}

void ClientProxy1_11::enter(int32_t x, int32_t y, uint32_t seq, KeyModifierMask mask, bool saver)
{
  ClientProxy1_10::enter(x, y, seq, mask, saver);
  m_active = m_requested && m_allowed;
}

bool ClientProxy1_11::leave()
{
  m_active = false;
  return ClientProxy1_10::leave();
}

void ClientProxy1_11::physicalKey(KeyButton button, bool down)
{
  const auto usage = deskflow::keyboard::hidUsage(button);
  if (m_active && usage) {
    // The Mac remaps modifiers locally. The Windows sender only knows the physical V key.
    constexpr uint8_t hidV = 0x19;
    if (down && usage == hidV)
      sendClipboardChunks(true);
    ProtocolUtil::writef(getStream(), kMsgDPhysicalKey, usage, down ? 1 : 0);
  }
}
