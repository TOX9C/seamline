/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "server/AudioPlayback.h"
#include "server/ClientProxy1_9.h"

class ClientProxy1_10 : public ClientProxy1_9
{
public:
  ClientProxy1_10(
      const std::string &name, deskflow::IStream *stream, Server *server, IEventQueue *events,
      deskflow::audio::PlaybackFactory playback
  );
  void setOptions(const OptionsList &options) override;

protected:
  bool parseMessage(const uint8_t *code) override;

private:
  deskflow::audio::Volume m_volume;
  deskflow::audio::PlaybackFactory m_openPlayback;
  bool m_offered = false;
  std::unique_ptr<deskflow::audio::Playback> m_playback;
};
