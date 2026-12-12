/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "server/ClientProxy1_11.h"

class ClientProxy1_12 : public ClientProxy1_11
{
public:
  ClientProxy1_12(
      const std::string &, deskflow::IStream *, Server *, IEventQueue *, deskflow::audio::PlaybackFactory,
      bool authenticated, deskflow::audio::PlaybackFactory microphone
  );
  void setOptions(const OptionsList &options) override;

protected:
  bool parseMessage(const uint8_t *code) override;

private:
  AudioReceiver m_microphone;
};
