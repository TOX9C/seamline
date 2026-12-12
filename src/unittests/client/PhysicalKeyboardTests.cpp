/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ProtocolTestHelpers.h"
#include "base/Log.h"
#include "client/ServerProxy1_11.h"
#include "deskflow/DeskflowException.h"
#include "server/ClientProxy1_11.h"

#ifdef SEAMLINE_KANATA
#include "client/MacKanata.h"
#include <QTemporaryFile>
#endif
#include <QTest>

using namespace deskflow::keyboard;

namespace {
class Timers : public HandlerEventQueue
{
public:
  EventQueueTimer timer;
  EventQueueTimer *newTimer(double seconds, void *target) override
  {
    return seconds == 0.001 ? &timer : HandlerEventQueue::newTimer(seconds, target);
  }
  void tick()
  {
    dispatchEvent(Event(EventTypes::Timer, &timer));
  }
};

class Receiver : public ServerProxy1_11
{
public:
  using ServerProxy1_11::ServerProxy1_11;
  void receive()
  {
    parseMessage(reinterpret_cast<const uint8_t *>(kMsgDPhysicalKey));
  }
};
} // namespace

class PhysicalKeyboardTests : public QObject
{
  Q_OBJECT
  Log m_log;
  TestAppUtil m_app;

private Q_SLOTS:
  void positions()
  {
    QCOMPARE(hidUsage(0x3a), 57);
    QCOMPARE(hidUsage(0x04), 32);
    QCOMPARE(hidUsage(0x51), 91);
    QCOMPARE(hidUsage(0x38), 226);
    QCOMPARE(hidUsage(0x138), 230);
    QCOMPARE(hidUsage(0x1d), 224);
    QCOMPARE(hidUsage(0x11d), 228);
    QCOMPARE(hidUsage(0x15b), 227);
    QCOMPARE(hidUsage(0x15c), 231);
    QCOMPARE(hidUsage(0x46), 0);
    QCOMPARE(hidUsage(0xffff), 0);
  }

  void onlyWhileActive()
  {
    HandlerEventQueue events;
    for (auto [request, allowed] : {std::pair{false, true}, {true, false}, {true, true}}) {
      auto *stream = new LoopbackStream;
      ClientProxy1_11 proxy("Mac", stream, undereferenceableServer(), &events, {}, allowed);
      stream->deliver((request ? QByteArray("CKAN") : QByteArray()) + infoMessage());
      events.dispatchEvent(Event(EventTypes::StreamInputReady, stream));
      QVERIFY(!proxy.usesPhysicalKeyboard());
      proxy.enter(0, 0, 1, 0, false);
      QCOMPARE(proxy.usesPhysicalKeyboard(), request && allowed);
      stream->takeWritten();
      proxy.physicalKey(0x3a, true);
      proxy.physicalKey(0x04, true);
      proxy.physicalKey(0x04, false);
      proxy.physicalKey(0x3a, false);
      proxy.physicalKey(0x138, true);
      proxy.physicalKey(0x138, false);
      proxy.physicalKey(0, true);
      const auto expected =
          QByteArray::fromHex("444b414e3901 444b414e2001 444b414e2000 444b414e3900 444b414ee601 444b414ee600");
      QCOMPARE(stream->takeWritten(), request && allowed ? expected : QByteArray());
      QVERIFY(proxy.leave());
      QVERIFY(!proxy.usesPhysicalKeyboard());
      proxy.physicalKey(0x138, true);
      QCOMPARE(stream->takeWritten(), QByteArray("COUT"));
      proxy.enter(0, 0, 2, 0, false);
      QCOMPARE(proxy.usesPhysicalKeyboard(), request && allowed);
    }
  }

  void rejectUnrequestedInput()
  {
    HandlerEventQueue events;
    LoopbackStream stream;
    Receiver receiver(undereferenceableClient(), &stream, &events, {}, {});
    stream.deliver(QByteArray::fromHex("e601"));
    QVERIFY_THROWS_EXCEPTION(BadClientException, receiver.receive());
  }

#ifdef SEAMLINE_KANATA
  void invalidConfig()
  {
    QTemporaryFile file;
    QVERIFY(file.open());
    file.write("(defsrc a)");
    file.close();
    Timers events;
    QVERIFY(!loadKanata(&events, file.fileName(), [](uint16_t, bool) {}));
  }

  void allPositions()
  {
    QTemporaryFile file;
    QVERIFY(file.open());
    file.write("(defcfg process-unmapped-keys yes) (defsrc a) (deflayer main a)");
    file.close();
    Timers events;
    std::vector<int> output;
    auto kb = loadKanata(&events, file.fileName(), [&](uint16_t key, bool down) {
      output.push_back(down ? key + 1 : -(key + 1));
    });
    QVERIFY(kb);
    for (uint16_t scan = 1; scan < 512; ++scan) {
      const auto usage = hidUsage(scan);
      if (!usage)
        continue;
      output.clear();
      const auto label = QByteArray::number(scan, 16);
      QVERIFY2(kb->key(usage, true), label.constData());
      QVERIFY2(kb->key(usage, false), label.constData());
      QVERIFY2(output.size() == 2 && output[0] == -output[1], label.constData());
    }
  }

  void layout()
  {
    // The optional local profile is exercised only for the explicit dry run.
    QTemporaryFile file;
    QVERIFY(file.open());
    file.write(R"(
      (defcfg process-unmapped-keys yes)
      (defsrc caps 3 ralt a rmet w)
      (deflayer main (tap-hold-press 200 200 esc (multi lsft lctl lalt lmet)) 3 ralt (tap-hold 200 200 a lctl)
        (tap-hold-press 250 250 ret (layer-while-held nav)) w)
      (deflayer nav _ _ _ _ _ up)
    )");
    file.close();
    Timers events;
    std::vector<int> output;
    const auto path = qEnvironmentVariable("SEAMLINE_TEST_KBD", file.fileName());
    auto kb = loadKanata(&events, path, [&](uint16_t vk, bool down) { output.push_back(down ? vk : -int(vk)); });
    QVERIFY(kb);
    auto stroke = [&](int scan, bool down) {
      QVERIFY(kb->key(hidUsage(scan), down));
      QTest::qSleep(10);
      events.tick();
    };
    stroke(0x3a, true);
    QVERIFY(output.empty());
    stroke(4, true);
    stroke(4, false);
    stroke(0x3a, false);
    QCOMPARE(output, std::vector<int>({56, 59, 58, 55, 20, -20, -56, -59, -58, -55}));
    output.clear();
    stroke(0x3a, true);
    stroke(0x3a, false);
    QCOMPARE(output, std::vector<int>({53, -53}));
    output.clear();
    stroke(0x138, true);
    stroke(0x138, false);
    QCOMPARE(output, std::vector<int>({61, -61}));
    output.clear();
    stroke(0x15c, true);
    stroke(0x11, true);
    stroke(0x11, false);
    stroke(0x15c, false);
    QCOMPARE(output, std::vector<int>({126, -126}));
    output.clear();
    stroke(4, true);
    stroke(4, true);
    stroke(4, false);
    QCOMPARE(output, std::vector<int>({20, 20, -20}));
    output.clear();
    stroke(0x1e, true);
    QTest::qSleep(215);
    events.tick();
    QCOMPARE(output, std::vector<int>({59}));
    kb->reset();
    QCOMPARE(output, std::vector<int>({59, -59}));
    output.clear();
    stroke(0x3a, true);
    kb->reset();
    events.tick();
    QVERIFY(output.empty());
    stroke(0x1d, true);
    stroke(0x1d, false);
    stroke(0x11d, true);
    stroke(0x11d, false);
    stroke(0x38, true);
    stroke(0x38, false);
    QCOMPARE(output, std::vector<int>({59, -59, 62, -62, 58, -58}));
    output.clear();
    stroke(0x138, true);
    kb.reset();
    QCOMPARE(output, std::vector<int>({61, -61}));
  }
#endif
};

QTEST_GUILESS_MAIN(PhysicalKeyboardTests)
#include "PhysicalKeyboardTests.moc"
