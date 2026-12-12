/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/ClientProxy1_12.h"

ClientProxy1_12::ClientProxy1_12(
    const std::string &name, deskflow::IStream *stream, Server *server, IEventQueue *events,
    deskflow::audio::PlaybackFactory playback, bool authenticated, deskflow::audio::PlaybackFactory microphone
)
    : ClientProxy1_11(name, stream, server, events, std::move(playback), authenticated),
      m_microphone(authenticated ? std::move(microphone) : deskflow::audio::PlaybackFactory{}, true)
{
}

void ClientProxy1_12::setOptions(const OptionsList &options)
{
  ClientProxy1_11::setOptions(options);
  m_microphone.offer(getStream());
}

bool ClientProxy1_12::parseMessage(const uint8_t *code)
{
  if (std::memcmp(code, kMsgCMicStop, 4) == 0) {
    m_microphone.stop();
    return true;
  }
  if (std::memcmp(code, kMsgDMic, 4) == 0)
    return m_microphone.receive(getStream(), getName());
  return ClientProxy1_11::parseMessage(code);
}
