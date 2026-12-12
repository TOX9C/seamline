/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "client/ServerProxy1_11.h"
#include "deskflow/MicrophoneSettings.h"

class ServerProxy1_12 : public ServerProxy1_11
{
public:
  ServerProxy1_12(
      Client *, deskflow::IStream *, IEventQueue *, deskflow::audio::CaptureFactory,
      std::unique_ptr<deskflow::keyboard::PhysicalKeyboard>, deskflow::audio::MicrophoneFactory microphone,
      const QString &target
  );

protected:
  ConnectionResult parseMessage(const uint8_t *code) override;

private:
  void refreshMicrophone();

  AudioSender m_microphone;
  const deskflow::audio::MicrophoneFactory m_openMicrophone;
  const QString m_target;
  QString m_device;
  bool m_offered = false;
  deskflow::audio::MicrophoneListener m_listener;
};
