/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "client/ServerProxy1_11.h"

class ServerProxy1_12 : public ServerProxy1_11
{
public:
  ServerProxy1_12(
      Client *, deskflow::IStream *, IEventQueue *, deskflow::audio::CaptureFactory,
      std::unique_ptr<deskflow::keyboard::PhysicalKeyboard>, deskflow::audio::CaptureFactory microphone
  );

protected:
  ConnectionResult parseMessage(const uint8_t *code) override;

private:
  AudioSender m_microphone;
};
