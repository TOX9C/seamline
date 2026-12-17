/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */
#pragma once

#include "client/ServerProxy1_10.h"
#include "deskflow/PhysicalKeyboard.h"

class ServerProxy1_11 : public ServerProxy1_10
{
public:
  ServerProxy1_11(
      Client *, deskflow::IStream *, IEventQueue *, deskflow::audio::CaptureFactory,
      std::unique_ptr<deskflow::keyboard::PhysicalKeyboard>, const QString &target = {}
  );

protected:
  void queryInfo() override;
  ConnectionResult parseMessage(const uint8_t *code) override;

private:
  std::unique_ptr<deskflow::keyboard::PhysicalKeyboard> m_keyboard;
  bool m_queried = false;
  bool m_active = false;
};
