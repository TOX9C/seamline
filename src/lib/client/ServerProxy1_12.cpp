/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/ServerProxy1_12.h"

ServerProxy1_12::ServerProxy1_12(
    Client *client, deskflow::IStream *stream, IEventQueue *events, deskflow::audio::CaptureFactory capture,
    std::unique_ptr<deskflow::keyboard::PhysicalKeyboard> keyboard, deskflow::audio::CaptureFactory microphone
)
    : ServerProxy1_11(client, stream, events, std::move(capture), std::move(keyboard)),
      m_microphone(stream, events, std::move(microphone), true)
{
}

ServerProxy::ConnectionResult ServerProxy1_12::parseMessage(const uint8_t *code)
{
  return m_microphone.handle(code) ? ConnectionResult::Okay : ServerProxy1_11::parseMessage(code);
}
