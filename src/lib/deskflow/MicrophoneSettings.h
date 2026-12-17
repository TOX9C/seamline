/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "base/IEventQueue.h"

#include <QString>

#include <map>
#include <mutex>
#include <utility>

namespace deskflow::audio {

struct AudioSettings
{
  QString target;
  QString device;
  bool receive = false;
  QString audioTarget;
  bool playAudio = false;
  bool operator==(const AudioSettings &) const = default;
};

using MicrophoneSettings = AudioSettings;

// The Qt thread reads the settings file. Each connected peer applies the
// latest snapshot on its own protocol queue, even when no audio timer exists.
class AudioSettingsListener
{
public:
  AudioSettingsListener(
      IEventQueue *events, void *target, const IEventQueue::EventHandler &handler,
      EventTypes eventType = EventTypes::MicrophoneChanged
  )
      : m_events(events),
        m_target(target),
        m_eventType(eventType)
  {
    m_events->addHandler(m_eventType, m_target, handler);
    std::scoped_lock lock(s_mutex);
    s_listeners.emplace(std::make_pair(m_target, m_eventType), m_events);
  }

  AudioSettingsListener(const AudioSettingsListener &) = delete;
  AudioSettingsListener &operator=(const AudioSettingsListener &) = delete;

  ~AudioSettingsListener()
  {
    std::scoped_lock lock(s_mutex);
    s_listeners.erase(std::make_pair(m_target, m_eventType));
    m_events->removeHandler(m_eventType, m_target);
  }

  static AudioSettings current()
  {
    std::scoped_lock lock(s_mutex);
    return s_settings;
  }

  static void update(const AudioSettings &settings)
  {
    std::scoped_lock lock(s_mutex);
    const auto previous = s_settings;
    if (previous == settings)
      return;
    s_settings = settings;
    const bool microphoneChanged = previous.target != settings.target || previous.device != settings.device ||
                                   previous.receive != settings.receive;
    const bool audioChanged = previous.audioTarget != settings.audioTarget || previous.playAudio != settings.playAudio;
    for (const auto &[listener, events] : s_listeners)
      if ((listener.second == EventTypes::MicrophoneChanged && microphoneChanged) ||
          (listener.second == EventTypes::AudioSettingsChanged && audioChanged))
        events->addEvent(Event(listener.second, listener.first));
  }

private:
  IEventQueue *m_events;
  void *m_target;
  EventTypes m_eventType;
  inline static std::mutex s_mutex;
  inline static AudioSettings s_settings;
  inline static std::map<std::pair<void *, EventTypes>, IEventQueue *> s_listeners;
};

using MicrophoneListener = AudioSettingsListener;

} // namespace deskflow::audio
