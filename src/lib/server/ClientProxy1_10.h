/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/MicrophoneSettings.h"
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

  class AudioReceiver
  {
  public:
    AudioReceiver(deskflow::audio::PlaybackFactory playback, bool microphone)
        : m_microphone(microphone),
          m_openPlayback(std::move(playback))
    {
    }
    void setEnabled(bool enabled, deskflow::IStream *stream);
    void stop();
    void offer(deskflow::IStream *stream);
    bool receive(deskflow::IStream *stream, const std::string &name);

  private:
    const bool m_microphone;
    deskflow::audio::Volume m_volume;
    deskflow::audio::PlaybackFactory m_openPlayback;
    bool m_offered = false;
    bool m_enabled = true;
    std::unique_ptr<deskflow::audio::Playback> m_playback;
  };

private:
  void refreshAudio();

  AudioReceiver m_audio;
  deskflow::audio::AudioSettingsListener m_listener;
};
