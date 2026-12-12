/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "client/AudioCapture.h"
#include "client/ServerProxy1_9.h"

#include <chrono>

class ServerProxy1_10 : public ServerProxy1_9
{
public:
  ServerProxy1_10(
      Client *client, deskflow::IStream *stream, IEventQueue *events, deskflow::audio::CaptureFactory capture
  );
  ~ServerProxy1_10() override;

protected:
  ConnectionResult parseMessage(const uint8_t *code) override;

private:
  deskflow::audio::Volume m_volume;
  void sendPackets();
  void stopCapture();

  IEventQueue *m_events;
  deskflow::audio::CaptureFactory m_startCapture;
  EventQueueTimer *m_timer = nullptr;
  std::unique_ptr<deskflow::audio::Capture> m_capture;
  unsigned m_pending = 0;
  std::chrono::steady_clock::time_point m_lastProgress;
  bool m_streaming = false;
};
