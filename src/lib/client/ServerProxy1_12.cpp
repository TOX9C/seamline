/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/ServerProxy1_12.h"

#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "deskflow/ipc/CoreIpc.h"

using namespace deskflow::audio;

ServerProxy1_12::ServerProxy1_12(
    Client *client, deskflow::IStream *stream, IEventQueue *events, CaptureFactory capture,
    std::unique_ptr<deskflow::keyboard::PhysicalKeyboard> keyboard, MicrophoneFactory microphone, const QString &target
)
    : ServerProxy1_11(client, stream, events, std::move(capture), std::move(keyboard), target),
      m_microphone(stream, events, {}, true),
      m_openMicrophone(std::move(microphone)),
      m_target(target),
      m_listener(events, this, [this](const auto &) { refreshMicrophone(); })
{
}

void ServerProxy1_12::refreshMicrophone()
{
  if (!m_openMicrophone || !m_offered || m_target.isEmpty())
    return;
  const auto settings = MicrophoneListener::current();
  // Consent always belongs to the destination captured when connecting.
  const auto device = settings.target == m_target ? settings.device : QString();
  if (device == m_device)
    return;
  m_device = device;
  m_microphone.stopCapture(true);
  if (device.isEmpty()) {
    ProtocolUtil::writef(getStream(), kMsgCMicStop);
    ipcSendToClient("microphoneState", "stopped");
  } else {
    // All devices produce the same format. Keep the Windows endpoint open.
    m_microphone.startCapture(m_openMicrophone(device));
  }
}

ServerProxy::ConnectionResult ServerProxy1_12::parseMessage(const uint8_t *code)
{
  if (std::memcmp(code, kMsgCMicOffer, 4) == 0) {
    m_offered = true;
    refreshMicrophone();
    return ConnectionResult::Okay;
  }
  if (std::memcmp(code, kMsgCMicStop, 4) == 0) {
    m_offered = false;
    m_device.clear();
    m_microphone.stopCapture();
    ipcSendToClient("microphoneState", "stopped");
    return ConnectionResult::Okay;
  }
  return m_microphone.handle(code) ? ConnectionResult::Okay : ServerProxy1_11::parseMessage(code);
}
