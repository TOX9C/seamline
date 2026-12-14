/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2015 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "server/ClientProxy1_6.h"

#include "base/Log.h"
#include "deskflow/ClipboardChunk.h"
#include "deskflow/OptionTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "io/IStream.h"
#include "server/Server.h"

#include <algorithm>
#include <cstring>

//
// ClientProxy1_6
//

ClientProxy1_6::ClientProxy1_6(const std::string &name, deskflow::IStream *stream, Server *server, IEventQueue *events)
    : ClientProxy1_5(name, stream, server, events),
      m_events(events)
{
}

void ClientProxy1_6::setClipboard(ClipboardID id, const IClipboard *clipboard)
{
  if (m_clipboard[id].m_dirty)
    setClipboardSnapshot(id, clipboard, std::make_shared<const std::string>(IClipboard::marshall(clipboard)));
}

void ClientProxy1_6::setClipboardSnapshot(ClipboardID id, const IClipboard *, std::shared_ptr<const std::string> data)
{
  if (!m_clipboard[id].m_dirty)
    return;

  m_clipboard[id].m_dirty = false;
  m_outgoing.push_back({id, std::move(data)});
  sendClipboardChunks();
}

void ClientProxy1_6::setClipboardDirty(ClipboardID id, bool dirty)
{
  ClientProxy1_5::setClipboardDirty(id, dirty);
  // A new start replaces an unfinished transfer at the receiver.
  std::erase_if(m_outgoing, [id](const Transfer &transfer) { return transfer.id == id; });
}

void ClientProxy1_6::keyDown(KeyID key, KeyModifierMask mask, KeyButton button, const std::string &language)
{
  finishClipboardBeforePaste(key, mask);
  ClientProxy1_5::keyDown(key, mask, button, language);
}

void ClientProxy1_6::finishClipboardBeforePaste(KeyID key, KeyModifierMask mask)
{
  // A paste must follow the end frame, even when the user presses it immediately after switching.
  if (((key == 'v' || key == 'V') && (mask & (KeyModifierControl | KeyModifierMeta | KeyModifierSuper))) ||
      (key == kKeyInsert && (mask & KeyModifierShift)))
    sendClipboardChunks(true);
}

void ClientProxy1_6::sendClipboardChunks(bool flush)
{
  // Both clipboard IDs share one assembly buffer on the client. Finish one before starting the next.
  constexpr size_t chunkSize = 256 * 1024;
  while (!m_outgoing.empty() && (flush || !m_waitingForEcho)) {
    auto &transfer = m_outgoing.front();
    if (transfer.offset == 0) {
      const auto size = std::to_string(transfer.data->size());
      ProtocolUtil::writef(getStream(), kMsgDClipboard, transfer.id, 0u, ChunkType::DataStart, &size);
    }
    const auto chunk = transfer.data->substr(transfer.offset, chunkSize);
    ProtocolUtil::writef(getStream(), kMsgDClipboard, transfer.id, 0u, ChunkType::DataChunk, &chunk);
    transfer.offset += chunk.size();
    if (transfer.offset < transfer.data->size()) {
      if (flush)
        continue;
      // The peer echoes CALV after consuming the preceding bytes, even with periodic heartbeats disabled.
      // Socket flush alone only means the OS accepted the bytes.
      m_waitingForEcho = true;
      keepAlive();
      return;
    }
    const std::string end;
    ProtocolUtil::writef(getStream(), kMsgDClipboard, transfer.id, 0u, ChunkType::DataEnd, &end);
    m_outgoing.pop_front();
  }
}

void ClientProxy1_6::setOptions(const OptionsList &options)
{
  ClientProxy1_5::setOptions(options);
  for (size_t i = 0; i + 1 < options.size(); i += 2) {
    const auto value = static_cast<OptionValue>(options[i + 1]);
    const bool disabled = options[i] == kOptionClipboardSharing && value == 0;
    if (!disabled && options[i] != kOptionClipboardSharingSize)
      continue;
    const auto limit = value > 0 ? static_cast<size_t>(value) * 1024 : 0;
    std::erase_if(m_outgoing, [&](const Transfer &transfer) {
      if (transfer.data->size() <= limit)
        return false;
      m_clipboard[transfer.id].m_dirty = true;
      return true;
    });
  }
}

bool ClientProxy1_6::parseMessage(const uint8_t *code)
{
  if (!ClientProxy1_5::parseMessage(code))
    return false;
  if (m_waitingForEcho && std::memcmp(code, kMsgCKeepAlive, 4) == 0) {
    m_waitingForEcho = false;
    sendClipboardChunks();
  }
  return true;
}

bool ClientProxy1_6::recvClipboard()
{
  // parse message
  ClipboardID id;
  uint32_t seq;

  auto r = ClipboardChunk::assemble(
      getStream(), m_clipboardDataCached, id, seq, m_clipboardChunkState, m_server->getMaximumClipboardSizeBytes()
  );

  if (r == TransferState::Started) {
    size_t size = ClipboardChunk::getExpectedSize(m_clipboardChunkState);
    LOG_DEBUG("receiving clipboard %d size=%zu", id, size);
  } else if (r == TransferState::Finished) {
    LOG(
        (CLOG_DEBUG "received client \"%s\" clipboard %d seqnum=%d, size=%zu", getName().c_str(), id, seq,
         m_clipboardDataCached.size())
    );
    // save clipboard
    m_clipboard[id].m_clipboard.unmarshall(m_clipboardDataCached, 0);
    m_clipboard[id].m_sequenceNumber = seq;
    m_clipboardDataCached.clear();
    m_clipboardDataCached.shrink_to_fit();

    // notify
    auto *info = new ClipboardInfo;
    info->m_id = id;
    info->m_sequenceNumber = seq;
    m_events->addEvent(Event(EventTypes::ClipboardChanged, getEventTarget(), info));
  } else if (r == TransferState::Error) {
    return false;
  }

  return true;
}
