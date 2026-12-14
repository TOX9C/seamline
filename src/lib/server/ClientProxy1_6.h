/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2015 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "deskflow/ClipboardChunk.h"
#include "server/ClientProxy1_5.h"

#include <deque>
#include <string>

class Server;
class IEventQueue;

//! Proxy for client implementing protocol version 1.6
class ClientProxy1_6 : public ClientProxy1_5
{
public:
  ClientProxy1_6(const std::string &name, deskflow::IStream *adoptedStream, Server *server, IEventQueue *events);
  ~ClientProxy1_6() override = default;

  void setClipboard(ClipboardID id, const IClipboard *clipboard) override;
  void setClipboardSnapshot(ClipboardID id, const IClipboard *, std::shared_ptr<const std::string> data) override;
  void setClipboardDirty(ClipboardID id, bool dirty) override;
  bool recvClipboard() override;
  void setOptions(const OptionsList &options) override;
  void keyDown(KeyID key, KeyModifierMask mask, KeyButton button, const std::string &language) override;

protected:
  bool parseMessage(const uint8_t *code) override;
  void finishClipboardBeforePaste(KeyID key, KeyModifierMask mask);
  void sendClipboardChunks(bool flush = false);

private:
  struct Transfer
  {
    ClipboardID id;
    std::shared_ptr<const std::string> data;
    size_t offset = 0;
  };

  std::deque<Transfer> m_outgoing;
  bool m_waitingForEcho = false;
  IEventQueue *m_events;
  std::string m_clipboardDataCached;
  ClipboardChunkAssemblyState m_clipboardChunkState;
};
