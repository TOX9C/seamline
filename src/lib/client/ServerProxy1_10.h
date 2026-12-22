/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "client/AudioCapture.h"
#include "client/ServerProxy1_9.h"
#include "deskflow/MicrophoneSettings.h"

#include <chrono>

class ServerProxy1_10 : public ServerProxy1_9
{
public:
  ServerProxy1_10(
      Client *client, deskflow::IStream *stream, IEventQueue *events, deskflow::audio::CaptureFactory capture,
      const QString &target = {}
  );

protected:
  ConnectionResult parseMessage(const uint8_t *code) override;

  class AudioSender
  {
  public:
    AudioSender(
        deskflow::IStream *stream, IEventQueue *events, deskflow::audio::CaptureFactory capture, bool microphone,
        const QString &target = {}
    );
    ~AudioSender();
    bool handle(const uint8_t *code);
    void refresh();
    void startCapture(std::shared_ptr<deskflow::audio::Capture> capture);
    void stopCapture(bool drainAcks = false);

  private:
    deskflow::IStream *m_stream;
    const bool m_microphone;
    const QString m_state;
    std::chrono::steady_clock::time_point m_lastInput;
    deskflow::audio::Volume m_volume;
    void sendPackets();

    IEventQueue *m_events;
    deskflow::audio::CaptureFactory m_startCapture;
    const QString m_target;
    bool m_offered = false;
    deskflow::audio::AudioSettingsListener m_listener;
    EventQueueTimer *m_timer = nullptr;
    std::shared_ptr<deskflow::audio::Capture> m_capture;
    unsigned m_pending = 0;
    unsigned m_previousPending = 0;
    unsigned m_silentPackets = 0;
    std::chrono::steady_clock::time_point m_lastProgress;
    bool m_streaming = false;
  };

private:
  AudioSender m_audio;
};
