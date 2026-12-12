/*
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "base/Event.h"
#include "base/EventQueueTimer.h"
#include "base/IEventQueue.h"
#include "deskflow/AppUtil.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "io/IStream.h"

#include <QByteArray>

#include <algorithm>
#include <cstring>
#include <map>
#include <vector>

class Client;
class Server;

namespace {
class TestAppUtil : public AppUtil
{
public:
  int run() override
  {
    return 0;
  }

  std::vector<std::string> getKeyboardLayoutList() override
  {
    return {"en"};
  }

  std::string getCurrentLanguageCode() override
  {
    return "en";
  }
};

//! A stream whose writes can be read back, like one end of a socket pair.
class LoopbackStream : public deskflow::IStream
{
public:
  QByteArray takeWritten()
  {
    auto bytes = m_written;
    m_written.clear();
    return bytes;
  }

  void deliver(const QByteArray &bytes)
  {
    m_incoming.append(bytes);
  }

  uint32_t read(void *buffer, uint32_t size) override
  {
    const auto n = static_cast<uint32_t>(std::min<qsizetype>(size, m_incoming.size()));
    if (buffer != nullptr) {
      std::memcpy(buffer, m_incoming.constData(), n);
    }
    m_incoming.remove(0, n);
    return n;
  }

  void write(const void *buffer, uint32_t n) override
  {
    m_written.append(static_cast<const char *>(buffer), n);
  }

  void close() override
  {
    m_closed = true;
  }

  void flush() override
  {
  }

  void shutdownInput() override
  {
  }

  void shutdownOutput() override
  {
  }

  void *getEventTarget() const override
  {
    return const_cast<LoopbackStream *>(this);
  }

  bool isReady() const override
  {
    return !m_incoming.isEmpty();
  }

  uint32_t getSize() const override
  {
    return static_cast<uint32_t>(m_incoming.size());
  }

  bool closed() const
  {
    return m_closed;
  }

private:
  QByteArray m_written;
  QByteArray m_incoming;
  bool m_closed = false;
};

//! Keeps handlers so a test can deliver stream events to them.
class HandlerEventQueue : public IEventQueue
{
public:
  bool dispatchEvent(const Event &event) override
  {
    const auto handler = m_handlers.find({event.getType(), event.getTarget()});
    if (handler == m_handlers.end()) {
      return false;
    }
    // Like EventQueue, keep the callable alive if it unregisters itself.
    const auto callback = handler->second;
    callback(event);
    return true;
  }

  void addHandler(EventTypes type, void *target, const EventHandler &handler) override
  {
    m_handlers[{type, target}] = handler;
  }

  void removeHandler(EventTypes type, void *target) override
  {
    m_handlers.erase({type, target});
  }

  void removeHandlers(void *target) override
  {
    std::erase_if(m_handlers, [target](const auto &entry) { return entry.first.second == target; });
  }

  int loop() override
  {
    return 0;
  }

  void adoptBuffer(IEventQueueBuffer *) override
  {
  }

  bool getEvent(Event &, double) override
  {
    return false;
  }

  void addEvent(Event &&event) override
  {
    added.push_back(event.getType());
    Event::deleteData(event);
  }

  EventQueueTimer audioTimer;
  EventQueueTimer secondAudioTimer;
  EventQueueTimer *newTimer(double seconds, void *) override
  {
    if (seconds != 0.01)
      return nullptr;
    return m_handlers.contains({EventTypes::Timer, &audioTimer}) ? &secondAudioTimer : &audioTimer;
  }

  EventQueueTimer *newOneShotTimer(double, void *) override
  {
    return nullptr;
  }

  void deleteTimer(EventQueueTimer *) override
  {
  }

  void waitForReady() const override
  {
  }

  void *getSystemTarget() override
  {
    return this;
  }

  std::vector<EventTypes> added;

private:
  std::map<std::pair<EventTypes, void *>, EventHandler> m_handlers;
};

Client *undereferenceableClient()
{
  // These tests use only proxy operations that do not call through to Client
  return reinterpret_cast<Client *>(0x1);
}

Server *undereferenceableServer()
{
  // the 1.4 and later proxy constructors only store the server
  return reinterpret_cast<Server *>(0x1);
}

QByteArray infoMessage()
{
  LoopbackStream stream;
  ProtocolUtil::writef(&stream, kMsgDInfo, 0, 0, 4000, 1440, 0, 100, 100);
  return stream.takeWritten();
}

} // namespace
