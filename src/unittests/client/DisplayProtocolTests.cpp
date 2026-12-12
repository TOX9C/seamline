/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "DisplayProtocolTests.h"

#include "ProtocolTestHelpers.h"
#include "client/Client.h"
#include "client/ServerProxy1_9.h"
#include "deskflow/Displays.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "server/ClientProxy1_9.h"

#include <QByteArray>
#include <QTest>

#include <algorithm>
#include <limits>
#include <string>
#include <vector>

using deskflow::DisplayRect;

Q_DECLARE_METATYPE(DisplayRect)

namespace {

QByteArray displaysMessage(const std::vector<DisplayRect> &displays)
{
  HandlerEventQueue events;
  LoopbackStream stream;
  ServerProxy1_9 sender(undereferenceableClient(), &stream, &events);
  sender.sendDisplays(displays);
  return stream.takeWritten();
}

//! The server's proxy for a 1.9 client, fed through its socket.
struct ServerSide
{
  HandlerEventQueue events;
  LoopbackStream *stream = new LoopbackStream;
  ClientProxy1_9 proxy{"MacBook-Air", stream, undereferenceableServer(), &events};

  void receive(const QByteArray &bytes)
  {
    stream->deliver(bytes);
    events.dispatchEvent(Event(EventTypes::StreamInputReady, stream->getEventTarget()));
  }
};

const std::vector<DisplayRect> kMacDisplays = {{0, 0, 1440, 900}, {1440, -270, 2560, 1440}};

} // namespace

void DisplayProtocolTests::initTestCase()
{
  // the 1.8 proxy constructor reads the keyboard layouts through AppUtil::instance()
  static TestAppUtil appUtil;
}

void DisplayProtocolTests::sendDisplays_wireFormat()
{
  const auto expected = "DDSP" + QByteArray::fromHex(
                                     "00000008"
                                     "00000000 00000000 000005a0 00000384"
                                     "000005a0 fffffef2 00000a00 000005a0"
                                 );
  QCOMPARE(displaysMessage(kMacDisplays), expected);
}

void DisplayProtocolTests::sendDisplays_serverReceivesList()
{
  ServerSide server;
  server.receive(infoMessage() + displaysMessage(kMacDisplays));

  QVERIFY(!server.stream->closed());
  QCOMPARE(server.proxy.getDisplays(), kMacDisplays);
}

void DisplayProtocolTests::noDisplayList_serverReportsNone()
{
  ServerSide server;
  server.receive(infoMessage());

  QVERIFY(server.proxy.getDisplays().empty());
}

void DisplayProtocolTests::newDisplayList_serverAnnouncesShapeChange()
{
  ServerSide server;
  server.receive(infoMessage() + displaysMessage(kMacDisplays));

  // a display is unplugged, and the list arrives after the shape
  server.events.added.clear();
  server.receive(displaysMessage({kMacDisplays[0]}));
  QCOMPARE(server.events.added, std::vector<EventTypes>({EventTypes::ComputerShapeChanged}));

  // the same list again changes nothing
  server.events.added.clear();
  server.receive(displaysMessage({kMacDisplays[0]}));
  QVERIFY(server.events.added.empty());
}

void DisplayProtocolTests::invalidDisplayList_serverKeepsConnectionAndPreviousList()
{
  ServerSide server;
  server.receive(infoMessage() + displaysMessage(kMacDisplays));

  // a display with no width is not a display
  server.receive(displaysMessage({{0, 0, 0, 900}}));

  QVERIFY(!server.stream->closed());
  QCOMPARE(server.proxy.getDisplays(), kMacDisplays);
}

void DisplayProtocolTests::displayEndPastInt32_serverKeepsConnectionAndPreviousList_data()
{
  constexpr auto kMax = std::numeric_limits<int32_t>::max();
  QTest::addColumn<DisplayRect>("display");
  QTest::newRow("right edge") << DisplayRect{kMax, 0, 2, 900};
  QTest::newRow("bottom edge") << DisplayRect{0, kMax - 899, 1440, 900};
}

void DisplayProtocolTests::displayEndPastInt32_serverKeepsConnectionAndPreviousList()
{
  QFETCH(DisplayRect, display);
  ServerSide server;
  server.receive(infoMessage() + displaysMessage(kMacDisplays));

  // x + w or y + h does not fit in 32 bits, so no point can be inside it
  server.receive(displaysMessage({kMacDisplays[0], display}));

  QVERIFY(!server.stream->closed());
  QCOMPARE(server.proxy.getDisplays(), kMacDisplays);
}

void DisplayProtocolTests::orderDisplays_leftToRightThenTopToBottom()
{
  const std::vector<DisplayRect> reported = {
      {1440, 0, 1920, 1080}, {0, 900, 1440, 900}, {0, 0, 1440, 900}, {1440, 0, 1920, 1080}
  };
  const std::vector<DisplayRect> expected = {{0, 0, 1440, 900}, {0, 900, 1440, 900}, {1440, 0, 1920, 1080}};

  QCOMPARE(deskflow::orderDisplays(reported), expected);
}

QTEST_MAIN(DisplayProtocolTests)
