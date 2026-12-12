/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */
#pragma once

#include "server/ClientProxy1_10.h"

class ClientProxy1_11 : public ClientProxy1_10
{
public:
  ClientProxy1_11(
      const std::string &, deskflow::IStream *, Server *, IEventQueue *, deskflow::audio::PlaybackFactory,
      bool allowPhysicalKeyboard
  );
  bool usesPhysicalKeyboard() const override;
  void enter(int32_t, int32_t, uint32_t, KeyModifierMask, bool) override;
  bool leave() override;
  void physicalKey(KeyButton button, bool down) override;

protected:
  bool parseHandshakeMessage(const uint8_t *code) override;

private:
  const bool m_allowed;
  bool m_requested = false;
  bool m_active = false;
};
