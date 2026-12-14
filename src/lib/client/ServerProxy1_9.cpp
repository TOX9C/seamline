/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/ServerProxy1_9.h"

#include "base/Log.h"
#include "client/Client.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"

ServerProxy1_9::ServerProxy1_9(Client *client, deskflow::IStream *stream, IEventQueue *events)
    : ServerProxy1_8(client, stream, events)
{
}

void ServerProxy1_9::queryInfo()
{
#if defined(__APPLE__)
  // Both clipboard IDs target one pasteboard. A grab alone leaves its contents intact on macOS.
  sendInfo(true);
#else
  ServerProxy1_8::queryInfo();
#endif
  sendDisplays(getClient()->getDisplays());
}

void ServerProxy1_9::sendDisplays(const std::vector<deskflow::DisplayRect> &displays)
{
  LOG_VERBOSE("sending %zu displays", displays.size());
  const auto values = deskflow::encodeDisplays(displays);
  ProtocolUtil::writef(getStream(), kMsgDDisplays, &values);
}
