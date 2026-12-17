/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/ServerProxy1_11.h"

#include "deskflow/DeskflowException.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "io/IStream.h"

#include <cstring>

ServerProxy1_11::ServerProxy1_11(
    Client *client, deskflow::IStream *stream, IEventQueue *events, deskflow::audio::CaptureFactory capture,
    std::unique_ptr<deskflow::keyboard::PhysicalKeyboard> keyboard, const QString &target
)
    : ServerProxy1_10(client, stream, events, std::move(capture), target),
      m_keyboard(std::move(keyboard))
{
}

void ServerProxy1_11::queryInfo()
{
  // DINF completes the server's handshake. Request physical keys before it, once.
  if (m_keyboard && !m_queried)
    ProtocolUtil::writef(getStream(), kMsgCPhysicalKeyboard);
  m_queried = true;
  ServerProxy1_10::queryInfo();
}

ServerProxy::ConnectionResult ServerProxy1_11::parseMessage(const uint8_t *code)
{
  if (std::memcmp(code, kMsgDPhysicalKey, 4) == 0) {
    uint8_t usage = 0, down = 0;
    if (!m_keyboard || !m_queried || !m_active || getStream()->getSize() != 2 ||
        !ProtocolUtil::readf(getStream(), kMsgDPhysicalKey + 4, &usage, &down) || down > 1 || !usage)
      throw BadClientException("invalid physical keyboard event");
    flushCompressedMouse();
    if (!m_keyboard->key(usage, down != 0))
      throw BadClientException("physical keyboard processing failed");
    return ConnectionResult::Okay;
  }
  if (std::memcmp(code, kMsgCLeave, 4) == 0) {
    m_active = false;
    if (m_keyboard)
      m_keyboard->reset();
  }
  const auto result = ServerProxy1_10::parseMessage(code);
  if (result == ConnectionResult::Okay && std::memcmp(code, kMsgCEnter, 4) == 0)
    m_active = true;
  return result;
}
