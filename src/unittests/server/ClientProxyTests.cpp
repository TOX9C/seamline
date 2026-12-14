/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ClientProxyTests.h"

#include "../client/ProtocolTestHelpers.h"
#include "deskflow/ClipboardChunk.h"
#include "deskflow/OptionTypes.h"
#include "io/IStream.h"
#include "server/ClientProxy1_0.h"
#include "server/ClientProxy1_1.h"
#include "server/ClientProxy1_12.h"
#include "server/ClientProxy1_6.h"
#include "server/ClientProxy1_7.h"
#include "server/ClientProxy1_8.h"

#include <memory>
#include <string>
#include <vector>

#include <QByteArray>
#include <QTest>

namespace {

std::unique_ptr<ClientProxy> makeProxy(int minor, deskflow::IStream *stream, IEventQueue *events)
{
  auto *server = undereferenceableServer();

  std::unique_ptr<ClientProxy> proxy;
  switch (minor) {
  case 0:
    proxy = std::make_unique<ClientProxy1_0>("client", stream, events);
    break;
  case 1:
    proxy = std::make_unique<ClientProxy1_1>("client", stream, events);
    break;
  case 6:
    proxy = std::make_unique<ClientProxy1_6>("client", stream, server, events);
    break;
  case 7:
    proxy = std::make_unique<ClientProxy1_7>("client", stream, server, events);
    break;
  case 8:
    proxy = std::make_unique<ClientProxy1_8>("client", stream, server, events);
    break;
  case 12:
    proxy = std::make_unique<ClientProxy1_12>(
        "client", stream, server, events, deskflow::audio::PlaybackFactory{}, true, deskflow::audio::PlaybackFactory{}
    );
    break;
  default:
    break;
  }
  return proxy;
}

struct ProxyUnderTest
{
  HandlerEventQueue events;
  LoopbackStream *stream = new LoopbackStream;
  std::unique_ptr<ClientProxy> proxy;

  explicit ProxyUnderTest(int minor) : proxy(makeProxy(minor, stream, &events))
  {
    // drop the query-info and layout-sync messages the constructors send
    stream->takeWritten();
  }
};

const KeyID kKey = 0x61;
const KeyModifierMask kMask = 0;
const KeyButton kButton = 0x1e;
const int32_t kCount = 3;
const std::string kLang = "en";

} // namespace

void ClientProxyTests::initTestCase()
{
  // the 1.8 constructor reads the keyboard layouts through AppUtil::instance()
  static TestAppUtil appUtil;
}

// These formats are frozen because shipped third-party clients parse them byte
// for byte: Synergy 1.4 through 1.14.1 negotiate 1.4 through 1.7, Barrier and
// Input Leap negotiate 1.6, and Synergy 1.14.2 onwards and Deskflow negotiate 1.8.
void ClientProxyTests::keyDown_data()
{
  QTest::addColumn<int>("minor");
  QTest::addColumn<QByteArray>("expected");

  QTest::newRow("1.0") << 0 << "DKDN" + QByteArray::fromHex("0061 0000");
  QTest::newRow("1.1") << 1 << "DKDN" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.6") << 6 << "DKDN" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.7") << 7 << "DKDN" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.8") << 8 << "DKDL" + QByteArray::fromHex("0061 0000 001e 00000002") + "en";
}

void ClientProxyTests::keyDown()
{
  QFETCH(int, minor);
  QFETCH(QByteArray, expected);

  ProxyUnderTest test(minor);
  test.proxy->keyDown(kKey, kMask, kButton, kLang);
  QCOMPARE(test.stream->takeWritten(), expected);
}

void ClientProxyTests::keyRepeat_data()
{
  QTest::addColumn<int>("minor");
  QTest::addColumn<QByteArray>("expected");

  QTest::newRow("1.0") << 0 << "DKRP" + QByteArray::fromHex("0061 0000 0003");
  QTest::newRow("1.1") << 1 << "DKRP" + QByteArray::fromHex("0061 0000 0003 001e");
  QTest::newRow("1.6") << 6 << "DKRP" + QByteArray::fromHex("0061 0000 0003 001e");
  QTest::newRow("1.7") << 7 << "DKRP" + QByteArray::fromHex("0061 0000 0003 001e");
  QTest::newRow("1.8") << 8 << "DKRP" + QByteArray::fromHex("0061 0000 0003 001e 00000002") + "en";
}

void ClientProxyTests::keyRepeat()
{
  QFETCH(int, minor);
  QFETCH(QByteArray, expected);

  ProxyUnderTest test(minor);
  test.proxy->keyRepeat(kKey, kMask, kCount, kButton, kLang);
  QCOMPARE(test.stream->takeWritten(), expected);
}

void ClientProxyTests::keyUp_data()
{
  QTest::addColumn<int>("minor");
  QTest::addColumn<QByteArray>("expected");

  QTest::newRow("1.0") << 0 << "DKUP" + QByteArray::fromHex("0061 0000");
  QTest::newRow("1.1") << 1 << "DKUP" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.6") << 6 << "DKUP" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.7") << 7 << "DKUP" + QByteArray::fromHex("0061 0000 001e");
  QTest::newRow("1.8") << 8 << "DKUP" + QByteArray::fromHex("0061 0000 001e");
}

void ClientProxyTests::keyUp()
{
  QFETCH(int, minor);
  QFETCH(QByteArray, expected);

  ProxyUnderTest test(minor);
  test.proxy->keyUp(kKey, kMask, kButton);
  QCOMPARE(test.stream->takeWritten(), expected);
}

void ClientProxyTests::mouseMovesDuringClipboardTransfer()
{
  ProxyUnderTest test(12);
  const auto receive = [&](const QByteArray &message) {
    test.stream->deliver(message);
    test.events.dispatchEvent(Event(EventTypes::StreamInputReady, test.stream));
    return test.stream->takeWritten();
  };
  LoopbackStream info;
  ProtocolUtil::writef(&info, kMsgDInfo, 0, 0, 4000, 1440, kSingleClipboardHint, 100, 100);
  receive(info.takeWritten());
  QVERIFY(test.proxy->hasSingleClipboard());

  Clipboard image;
  image.open(0);
  image.add(IClipboard::Format::Bitmap, std::string(3 * 1024 * 1024, 'x'));
  image.close();
  const auto expected = image.marshall();
  test.proxy->setClipboard(kClipboardClipboard, &image);
  auto packet = test.stream->takeWritten();
  QVERIFY(packet.startsWith("DCLP"));
  QVERIFY(packet.endsWith("CALV"));
  QVERIFY(packet.size() < 512 * 1024);
  test.proxy->mouseMove(42, 23);
  QCOMPARE(test.stream->takeWritten(), "DMMV" + QByteArray::fromHex("002a 0017"));
  QVERIFY(receive("CNOP").isEmpty());

  ClipboardChunkAssemblyState state;
  std::string data;
  ClipboardID id = kClipboardEnd;
  uint32_t sequence = 1;
  int completed = 0;
  for (int i = 0; i < 128 && !packet.isEmpty(); ++i) {
    LoopbackStream reader;
    reader.deliver(packet);
    packet.clear();
    while (reader.isReady()) {
      char code[4];
      QCOMPARE(reader.read(code, 4), 4u);
      if (std::memcmp(code, "CALV", 4) == 0) {
        QVERIFY(!reader.isReady());
        packet = receive("CALV");
        QVERIFY(!packet.isEmpty());
        continue;
      }
      QVERIFY(std::memcmp(code, "DCLP", 4) == 0);
      auto result = ClipboardChunk::assemble(&reader, data, id, sequence, state, expected.size());
      QVERIFY(result != TransferState::Error && result != TransferState::Oversize);
      if (result == TransferState::Finished) {
        QCOMPARE(id, kClipboardClipboard);
        QCOMPARE(sequence, 0u);
        QCOMPARE(data, expected);
        ++completed;
      }
    }
  }
  QCOMPARE(completed, 1);
  QVERIFY(receive("CALV").isEmpty());
}

void ClientProxyTests::newClipboardReplacesIncompleteImage()
{
  ProxyUnderTest test(8);
  test.stream->deliver(infoMessage());
  test.events.dispatchEvent(Event(EventTypes::StreamInputReady, test.stream));
  test.stream->takeWritten();

  Clipboard clip;
  clip.open(0);
  clip.add(IClipboard::Format::Bitmap, std::string(1024 * 1024, 'x'));
  clip.close();
  test.proxy->setClipboard(kClipboardClipboard, &clip);
  QVERIFY(test.stream->takeWritten().endsWith("CALV"));

  clip.open(0);
  clip.empty();
  clip.add(IClipboard::Format::Text, "copied later");
  clip.close();
  test.proxy->setClipboardDirty(kClipboardClipboard, true);
  test.proxy->setClipboard(kClipboardClipboard, &clip);
  test.stream->deliver("CALV");
  test.events.dispatchEvent(Event(EventTypes::StreamInputReady, test.stream));
  const auto updated = test.stream->takeWritten();
  QVERIFY(updated.startsWith("DCLP"));
  QVERIFY(updated.contains("copied later"));
  QVERIFY(updated.size() < 256);
}

void ClientProxyTests::pasteFollowsImageEnd()
{
  for (const bool physical : {false, true}) {
    ProxyUnderTest test(12);
    test.stream->deliver("CKAN" + infoMessage());
    test.events.dispatchEvent(Event(EventTypes::StreamInputReady, test.stream));
    test.proxy->enter(100, 100, 1, 0, false);
    test.stream->takeWritten();

    Clipboard image;
    image.open(0);
    image.add(IClipboard::Format::Bitmap, std::string(1024 * 1024, 'a'));
    image.close();
    test.proxy->setClipboard(kClipboardClipboard, &image);
    QVERIFY(test.stream->takeWritten().endsWith("CALV"));
    if (physical)
      test.proxy->physicalKey(0x2f, true);
    else
      test.proxy->keyDown('v', KeyModifierMeta, 0x2f, "en");

    const auto packet = test.stream->takeWritten();
    const auto endFrame = "DCLP" + QByteArray::fromHex("00 00000000 03 00000000");
    QVERIFY(packet.contains(endFrame + (physical ? "DKAN" : "DKDL")));
    test.stream->deliver("CALV");
    test.events.dispatchEvent(Event(EventTypes::StreamInputReady, test.stream));
    QVERIFY(test.stream->takeWritten().isEmpty());
  }
}

void ClientProxyTests::disableSharingCancelsPendingImage()
{
  ProxyUnderTest test(8);
  test.stream->deliver(infoMessage());
  test.events.dispatchEvent(Event(EventTypes::StreamInputReady, test.stream));
  QVERIFY(!test.proxy->hasSingleClipboard());
  test.stream->takeWritten();

  Clipboard image;
  image.open(0);
  image.add(IClipboard::Format::Bitmap, std::string(1024 * 1024, 'a'));
  image.close();
  test.proxy->setClipboard(kClipboardClipboard, &image);
  test.proxy->setClipboard(kClipboardSelection, &image);
  QVERIFY(test.stream->takeWritten().endsWith("CALV"));
  test.proxy->setOptions({kOptionClipboardSharing, 0});
  test.stream->takeWritten();
  test.stream->deliver("CALV");
  test.events.dispatchEvent(Event(EventTypes::StreamInputReady, test.stream));
  QVERIFY(test.stream->takeWritten().isEmpty());
}

QTEST_MAIN(ClientProxyTests)
