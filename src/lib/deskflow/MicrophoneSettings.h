/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "base/IEventQueue.h"

#include <QString>

#include <map>
#include <mutex>

namespace deskflow::audio {

struct MicrophoneSettings
{
  QString target;
  QString device;
  bool receive = false;
  bool operator==(const MicrophoneSettings &) const = default;
};

// The Qt thread reads the settings file. Each connected peer applies the
// latest snapshot on its own protocol queue, even when no audio timer exists.
class MicrophoneListener
{
public:
  MicrophoneListener(IEventQueue *events, void *target, const IEventQueue::EventHandler &handler)
      : m_events(events),
        m_target(target)
  {
    m_events->addHandler(EventTypes::MicrophoneChanged, m_target, handler);
    std::scoped_lock lock(s_mutex);
    s_listeners.emplace(m_target, m_events);
  }

  MicrophoneListener(const MicrophoneListener &) = delete;
  MicrophoneListener &operator=(const MicrophoneListener &) = delete;

  ~MicrophoneListener()
  {
    std::scoped_lock lock(s_mutex);
    s_listeners.erase(m_target);
    m_events->removeHandler(EventTypes::MicrophoneChanged, m_target);
  }

  static MicrophoneSettings current()
  {
    std::scoped_lock lock(s_mutex);
    return s_settings;
  }

  static void update(const MicrophoneSettings &settings)
  {
    std::scoped_lock lock(s_mutex);
    if (s_settings == settings)
      return;
    s_settings = settings;
    for (const auto &[target, events] : s_listeners)
      events->addEvent(Event(EventTypes::MicrophoneChanged, target));
  }

private:
  IEventQueue *m_events;
  void *m_target;
  inline static std::mutex s_mutex;
  inline static MicrophoneSettings s_settings;
  inline static std::map<void *, IEventQueue *> s_listeners;
};

} // namespace deskflow::audio
