/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/ClientProxy1_10.h"

#include "base/Log.h"
#include "deskflow/ProtocolUtil.h"
#include "io/IStream.h"

using namespace deskflow::audio;

ClientProxy1_10::ClientProxy1_10(
    const std::string &name, deskflow::IStream *stream, Server *server, IEventQueue *events,
    deskflow::audio::PlaybackFactory playback
)
    : ClientProxy1_9(name, stream, server, events),
      m_openPlayback(std::move(playback))
{
}

void ClientProxy1_10::setOptions(const OptionsList &options)
{
  ClientProxy1_9::setOptions(options);
  // Server::adoptClient sends options only after checking the client's name.
  if (m_openPlayback && !m_offered) {
    m_offered = true;
    ProtocolUtil::writef(getStream(), kMsgCAudioOffer);
  }
}

bool ClientProxy1_10::parseMessage(const uint8_t *code)
{
  if (std::memcmp(code, kMsgDAudio, 4) != 0)
    return ClientProxy1_9::parseMessage(code);

  Packet packet;
  packet.size = getStream()->getSize();
  const auto rate = sampleRate(packet.size);
  if (!rate || !m_offered || !m_openPlayback) {
    getStream()->read(nullptr, packet.size);
    return true;
  }
  if (getStream()->read(packet.data.data(), packet.size) != packet.size)
    return false;
  m_volume.apply(packet, playbackVolume.load(std::memory_order_relaxed));
  if (!m_playback)
    m_playback = m_openPlayback(rate);
  if (!m_playback || !m_playback->play(packet)) {
    LOG_WARN("could not play audio from \"%s\", check the default audio output", getName().c_str());
    m_openPlayback = {};
    m_playback.reset();
    ProtocolUtil::writef(getStream(), kMsgCAudioStop);
  } else {
    ProtocolUtil::writef(getStream(), kMsgCAudioAck);
  }
  return true;
}
