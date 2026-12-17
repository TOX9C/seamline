/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/ClientProxy1_10.h"

#include "base/Log.h"
#include "deskflow/ProtocolUtil.h"
#include "deskflow/ipc/CoreIpc.h"
#include "io/IStream.h"

using namespace deskflow::audio;

ClientProxy1_10::ClientProxy1_10(
    const std::string &name, deskflow::IStream *stream, Server *server, IEventQueue *events,
    deskflow::audio::PlaybackFactory playback
)
    : ClientProxy1_9(name, stream, server, events),
      m_audio(std::move(playback), false),
      m_listener(events, this, [this](const auto &) { refreshAudio(); }, deskflow::EventTypes::AudioSettingsChanged)
{
}

void ClientProxy1_10::setOptions(const OptionsList &options)
{
  ClientProxy1_9::setOptions(options);
  refreshAudio();
}

void ClientProxy1_10::refreshAudio()
{
  m_audio.setEnabled(deskflow::audio::AudioSettingsListener::current().playAudio, getStream());
  m_audio.offer(getStream());
}

void ClientProxy1_10::AudioReceiver::setEnabled(bool enabled, deskflow::IStream *stream)
{
  if (m_enabled == enabled)
    return;
  m_enabled = enabled;
  if (!m_enabled) {
    stop();
    if (m_offered) {
      ProtocolUtil::writef(stream, m_microphone ? kMsgCMicStop : kMsgCAudioStop);
      m_offered = false;
    }
  }
}

void ClientProxy1_10::AudioReceiver::stop()
{
  if (m_microphone && m_playback)
    ipcSendToClient("microphoneState", "stopped");
  m_playback.reset();
}

void ClientProxy1_10::AudioReceiver::offer(deskflow::IStream *stream)
{
  // Server::adoptClient sends options only after checking the client's name.
  if (m_openPlayback && m_enabled && !m_offered) {
    m_offered = true;
    ProtocolUtil::writef(stream, m_microphone ? kMsgCMicOffer : kMsgCAudioOffer);
  }
}

bool ClientProxy1_10::parseMessage(const uint8_t *code)
{
  if (std::memcmp(code, kMsgCAudioStop, 4) == 0) {
    m_audio.stop();
    return true;
  }
  if (std::memcmp(code, kMsgDAudio, 4) != 0)
    return ClientProxy1_9::parseMessage(code);

  return m_audio.receive(getStream(), getName());
}

bool ClientProxy1_10::AudioReceiver::receive(deskflow::IStream *stream, const std::string &name)
{
  Packet packet;
  packet.size = stream->getSize();
  const auto rate = sampleRate(packet.size);
  if (!rate || !m_offered || !m_enabled || !m_openPlayback) {
    stream->read(nullptr, packet.size);
    return true;
  }
  if (stream->read(packet.data.data(), packet.size) != packet.size)
    return false;
  if (!m_microphone)
    m_volume.apply(packet, playbackVolume.load(std::memory_order_relaxed));
  const bool opening = !m_playback;
  if (opening)
    m_playback = m_openPlayback(rate);
  if (!m_playback || !m_playback->play(packet)) {
    if (m_microphone)
      LOG_WARN("could not route microphone from \"%s\" to VB-CABLE", name.c_str());
    else
      LOG_WARN("could not play audio from \"%s\", check the default audio output", name.c_str());
    if (m_microphone)
      ipcSendToClient("microphoneState", "playbackFailed");
    m_openPlayback = {};
    m_playback.reset();
    ProtocolUtil::writef(stream, m_microphone ? kMsgCMicStop : kMsgCAudioStop);
  } else {
    if (m_microphone && opening)
      ipcSendToClient("microphoneState", "streaming");
    ProtocolUtil::writef(stream, m_microphone ? kMsgCMicAck : kMsgCAudioAck);
  }
  return true;
}
