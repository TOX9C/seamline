/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/ClientProxy1_12.h"

#include "deskflow/ProtocolUtil.h"
#include "io/IStream.h"

ClientProxy1_12::ClientProxy1_12(
    const std::string &name, deskflow::IStream *stream, Server *server, IEventQueue *events,
    deskflow::audio::PlaybackFactory playback, bool authenticated, deskflow::audio::PlaybackFactory microphone
)
    : ClientProxy1_11(name, stream, server, events, std::move(playback), authenticated),
      m_openMicrophone(authenticated ? std::move(microphone) : deskflow::audio::PlaybackFactory{}),
      m_listener(events, this, [this](const auto &) { refreshMicrophone(); })
{
}

void ClientProxy1_12::setOptions(const OptionsList &options)
{
  ClientProxy1_11::setOptions(options);
  m_admitted = true;
  refreshMicrophone();
}

void ClientProxy1_12::refreshMicrophone()
{
  if (!m_admitted || !m_openMicrophone)
    return;
  if (deskflow::audio::MicrophoneListener::current().receive) {
    if (!m_microphone) {
      m_microphone.emplace(m_openMicrophone, true);
      m_microphone->offer(getStream());
    }
  } else if (m_microphone) {
    m_microphone.reset();
    ProtocolUtil::writef(getStream(), kMsgCMicStop);
  }
}

bool ClientProxy1_12::parseMessage(const uint8_t *code)
{
  if (std::memcmp(code, kMsgCMicStop, 4) == 0) {
    // A sender may resume on the same connection while consent is active.
    if (m_microphone)
      m_microphone->stop();
    return true;
  }
  if (std::memcmp(code, kMsgDMic, 4) == 0) {
    if (m_microphone)
      return m_microphone->receive(getStream(), getName());
    getStream()->read(nullptr, getStream()->getSize());
    return true;
  }
  return ClientProxy1_11::parseMessage(code);
}
