/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/ServerProxy1_10.h"

#include "base/IEventQueue.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "deskflow/ipc/CoreIpc.h"
#include "io/IStream.h"

using namespace deskflow::audio;

ServerProxy1_10::ServerProxy1_10(
    Client *client, deskflow::IStream *stream, IEventQueue *events, deskflow::audio::CaptureFactory capture,
    const QString &target
)
    : ServerProxy1_9(client, stream, events),
      m_audio(stream, events, std::move(capture), false, target)
{
}

ServerProxy::ConnectionResult ServerProxy1_10::parseMessage(const uint8_t *code)
{
  return m_audio.handle(code) ? ConnectionResult::Okay : ServerProxy1_9::parseMessage(code);
}

ServerProxy1_10::AudioSender::AudioSender(
    deskflow::IStream *stream, IEventQueue *events, CaptureFactory capture, bool microphone, const QString &target
)
    : m_stream(stream),
      m_microphone(microphone),
      m_state(microphone ? "microphoneState" : "audioState"),
      m_events(events),
      m_startCapture(std::move(capture)),
      m_target(target),
      m_listener(events, this, [this](const auto &) { refresh(); }, deskflow::EventTypes::AudioSettingsChanged)
{
}

ServerProxy1_10::AudioSender::~AudioSender()
{
  stopCapture();
}

void ServerProxy1_10::AudioSender::stopCapture(bool drainAcks)
{
  if (m_timer) {
    m_events->removeHandler(EventTypes::Timer, m_timer);
    m_events->deleteTimer(m_timer);
    m_timer = nullptr;
  }
  m_capture.reset();
  // A local switch does not cancel acknowledgements already in flight.
  // Count them against the same window without marking the new input live.
  if (!drainAcks)
    m_pending = 0;
  m_previousPending = m_pending;
  m_streaming = false;
}

void ServerProxy1_10::AudioSender::startCapture(std::shared_ptr<Capture> capture)
{
  m_capture = std::move(capture);
  if (!m_capture) {
    ipcSendToClient(m_state, "captureFailed");
    return;
  }
  m_lastInput = m_lastProgress = std::chrono::steady_clock::now();
  m_silentPackets = 0;
  m_timer = m_events->newTimer(0.01, nullptr);
  m_events->addHandler(EventTypes::Timer, m_timer, [this](const auto &) { sendPackets(); });
  ipcSendToClient(m_state, "starting");
}

void ServerProxy1_10::AudioSender::refresh()
{
  if (!m_offered || m_microphone)
    return;

  const auto settings = deskflow::audio::AudioSettingsListener::current();
  const bool enabled = m_target.isEmpty() || settings.audioTarget == m_target;
  if (!enabled) {
    if (m_capture) {
      stopCapture();
      ipcSendToClient(m_state, "stopped");
    }
    return;
  }

  if (!m_capture && m_startCapture)
    startCapture(m_startCapture());
}

bool ServerProxy1_10::AudioSender::handle(const uint8_t *code)
{
  if (!m_microphone && std::memcmp(code, kMsgCAudioOffer, 4) == 0) {
    if (!m_offered) {
      m_offered = true;
      refresh();
    }
  } else if (std::memcmp(code, m_microphone ? kMsgCMicAck : kMsgCAudioAck, 4) == 0) {
    if (m_pending) {
      --m_pending;
      m_lastProgress = std::chrono::steady_clock::now();
      if (m_previousPending)
        --m_previousPending;
      else if (!m_streaming) {
        m_streaming = true;
        ipcSendToClient(m_state, "streaming");
      }
    }
  } else if (!m_microphone && std::memcmp(code, kMsgCAudioStop, 4) == 0) {
    if (m_capture) {
      stopCapture();
      ipcSendToClient(m_state, "playbackFailed");
    }
  } else {
    return false;
  }
  return true;
}

void ServerProxy1_10::AudioSender::sendPackets()
{
  // Release the device even if only this stream has stalled.
  const auto now = std::chrono::steady_clock::now();
  if (m_microphone && (m_capture->failed || now - m_lastInput >= std::chrono::seconds(3))) {
    stopCapture();
    ProtocolUtil::writef(m_stream, kMsgCMicStop);
    ipcSendToClient(m_state, "captureFailed");
    return;
  }
  if (m_pending && now - m_lastProgress >= std::chrono::seconds(2)) {
    stopCapture();
    if (m_microphone)
      ProtocolUtil::writef(m_stream, kMsgCMicStop);
    ipcSendToClient(m_state, "playbackFailed");
    return;
  }

  // Only the protocol thread writes to the packet stream. Drain stale audio
  // even while the peer is behind so a stall cannot grow the socket queue.
  Packet packet;
  for (unsigned i = 0; i < kWindow && m_capture->buffer.pop(packet); ++i) {
    m_lastInput = now;
    if (m_pending >= kSendWindow)
      continue;
    if (!m_microphone)
      m_volume.apply(packet, sendVolume.load(std::memory_order_relaxed));
    // An idle Mac still captures a constant stream of zeros. Stop sending once
    // the receiver has played out the last sound. It refills its buffer when
    // packets resume. Microphones keep sending, their silence means a fault.
    if (m_microphone || !isSilent(packet))
      m_silentPackets = 0;
    else if (m_silentPackets >= kSilenceHold)
      continue;
    else
      ++m_silentPackets;
    std::array<uint8_t, 4 + kMaxFrames * kFrameBytes> message;
    std::memcpy(message.data(), m_microphone ? kMsgDMic : kMsgDAudio, 4);
    std::memcpy(message.data() + 4, packet.data.data(), packet.size);
    m_stream->write(message.data(), packet.size + 4);
    if (!m_pending)
      m_lastProgress = now;
    ++m_pending;
  }
}
