/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/ServerProxy1_10.h"

#include "base/IEventQueue.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ipc/CoreIpc.h"
#include "io/IStream.h"

using namespace deskflow::audio;

ServerProxy1_10::ServerProxy1_10(
    Client *client, deskflow::IStream *stream, IEventQueue *events, deskflow::audio::CaptureFactory capture
)
    : ServerProxy1_9(client, stream, events),
      m_events(events),
      m_startCapture(std::move(capture))
{
}

ServerProxy1_10::~ServerProxy1_10()
{
  stopCapture();
}

void ServerProxy1_10::stopCapture()
{
  if (m_timer) {
    m_events->removeHandler(EventTypes::Timer, m_timer);
    m_events->deleteTimer(m_timer);
    m_timer = nullptr;
  }
  m_capture.reset();
}

ServerProxy::ConnectionResult ServerProxy1_10::parseMessage(const uint8_t *code)
{
  if (std::memcmp(code, kMsgCAudioOffer, 4) == 0) {
    if (m_startCapture) {
      // One offer per connection. Never let a peer repeatedly trigger a permission prompt.
      m_capture = m_startCapture();
      m_startCapture = {};
      if (m_capture) {
        m_timer = m_events->newTimer(0.01, nullptr);
        m_events->addHandler(EventTypes::Timer, m_timer, [this](const auto &) { sendPackets(); });
        ipcSendToClient("audioState", "starting");
      } else {
        ipcSendToClient("audioState", "captureFailed");
      }
    }
  } else if (std::memcmp(code, kMsgCAudioAck, 4) == 0) {
    if (m_capture && m_pending) {
      --m_pending;
      m_lastProgress = std::chrono::steady_clock::now();
      if (!m_streaming) {
        m_streaming = true;
        ipcSendToClient("audioState", "streaming");
      }
    }
  } else if (std::memcmp(code, kMsgCAudioStop, 4) == 0) {
    if (m_capture) {
      stopCapture();
      ipcSendToClient("audioState", "playbackFailed");
    }
  } else {
    return ServerProxy1_9::parseMessage(code);
  }
  return ConnectionResult::Okay;
}

void ServerProxy1_10::sendPackets()
{
  // A live input connection can outlast a stalled audio receiver. Release
  // the muted tap if outstanding audio stops getting acknowledged.
  const auto now = std::chrono::steady_clock::now();
  if (m_pending && now - m_lastProgress >= std::chrono::seconds(2)) {
    stopCapture();
    ipcSendToClient("audioState", "playbackFailed");
    return;
  }

  // Only the protocol thread writes to the packet stream. Drain stale audio
  // even while the peer is behind so a stall cannot grow the socket queue.
  Packet packet;
  for (unsigned i = 0; i < kWindow && m_capture->buffer.pop(packet); ++i) {
    if (m_pending >= kWindow)
      continue;
    m_volume.apply(packet, sendVolume.load(std::memory_order_relaxed));
    std::array<uint8_t, 4 + kMaxFrames * kFrameBytes> message;
    std::memcpy(message.data(), kMsgDAudio, 4);
    std::memcpy(message.data() + 4, packet.data.data(), packet.size);
    getStream()->write(message.data(), packet.size + 4);
    if (!m_pending)
      m_lastProgress = now;
    ++m_pending;
  }
}
