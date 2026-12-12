/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ProtocolTestHelpers.h"
#include "base/Log.h"
#include "client/ServerProxy1_10.h"
#include "deskflow/ipc/CoreIpcServer.h"
#include "server/ClientProxy1_10.h"

#include <QTest>

#include <limits>

using namespace deskflow::audio;

namespace {

class Sender : public ServerProxy1_10
{
public:
  using ServerProxy1_10::ServerProxy1_10;
  void receive(const char *command)
  {
    parseMessage(reinterpret_cast<const uint8_t *>(command));
  }
};

class Output : public Playback
{
public:
  explicit Output(QByteArray &received) : m_received(received)
  {
  }
  bool play(const Packet &packet) override
  {
    m_received.append(reinterpret_cast<const char *>(packet.data.data()), packet.size);
    return true;
  }

private:
  QByteArray &m_received;
};

struct Receiver
{
  HandlerEventQueue events;
  LoopbackStream *stream = new LoopbackStream;
  ClientProxy1_10 proxy;

  explicit Receiver(PlaybackFactory playback)
      : proxy("Mac", stream, undereferenceableServer(), &events, std::move(playback))
  {
    receive(infoMessage());
    stream->takeWritten();
  }

  QByteArray receive(const QByteArray &message)
  {
    stream->deliver(message);
    events.dispatchEvent(Event(EventTypes::StreamInputReady, stream));
    return stream->takeWritten();
  }
};

} // namespace

class AudioProtocolTests : public QObject
{
  Q_OBJECT
  Log m_log;
  TestAppUtil m_app;
  deskflow::core::ipc::CoreIpcServer m_ipc{nullptr};

private Q_SLOTS:
  void stereoAcrossCallbacks()
  {
    CaptureBuffer buffer;
    std::array<float, 882> values{};
    values[0] = -2;
    values[1] = 2;
    values[2] = 0.5f;
    values[3] = -0.5f;
    values[4] = std::numeric_limits<float>::quiet_NaN();
    buffer.push(values.data(), values.data() + 1, 2, 128, 441);
    Packet packet;
    QVERIFY(!buffer.pop(packet));
    buffer.push(values.data() + 256, values.data() + 257, 2, 313, 441);
    QVERIFY(buffer.pop(packet));
    QCOMPARE(sampleRate(packet.size), 44100u);
    QCOMPARE(
        QByteArray(reinterpret_cast<const char *>(packet.data.data()), 10), QByteArray::fromHex("0080ff7f004000c00000")
    );
    QVERIFY(!buffer.pop(packet));
  }

  void boundedCapture()
  {
    CaptureBuffer buffer;
    std::array<float, 480> samples{};
    for (unsigned i = 0; i < kWindow + 20; ++i)
      buffer.push(samples.data(), samples.data(), 1, 480, 480);
    Packet packet;
    for (unsigned i = 0; i < kWindow; ++i)
      QVERIFY(buffer.pop(packet));
    QVERIFY(!buffer.pop(packet));
    buffer.push(samples.data(), samples.data(), 1, 480, 480);
    QVERIFY(buffer.pop(packet));
  }

  void disconnectStopsCapture()
  {
    LoopbackStream stream;
    HandlerEventQueue events;
    {
      Sender disabled(undereferenceableClient(), &stream, &events, {});
      disabled.receive("CAOF");
      QVERIFY(!events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer)));
    }
    {
      Sender enabled(undereferenceableClient(), &stream, &events, [] { return std::make_unique<Capture>(); });
      enabled.receive("CAOF");
      QVERIFY(events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer)));
    }
    QVERIFY(!events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer)));
  }

  void stalledReceiverReleasesCapture()
  {
    LoopbackStream stream;
    HandlerEventQueue events;
    Capture *input = nullptr;
    Sender sender(undereferenceableClient(), &stream, &events, [&] {
      auto source = std::make_unique<Capture>();
      input = source.get();
      return source;
    });
    sender.receive("CAOF");
    QVERIFY(input);
    std::array<float, 480> samples{};
    input->buffer.push(samples.data(), samples.data(), 1, 480, 480);
    auto tick = [&] { return events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer)); };
    QVERIFY(tick());
    QVERIFY(stream.takeWritten().startsWith("DAUD"));
    QTest::qWait(2050);
    QVERIFY(tick());
    QVERIFY(!tick());
    QVERIFY(!stream.closed());
    sender.receive("CAAK");
    QVERIFY(!tick());
  }

  void offerAndPlayback()
  {
    QByteArray received;
    uint32_t rate = 0;
    Receiver receiver([&](uint32_t hz) {
      rate = hz;
      return std::make_unique<Output>(received);
    });
    const auto data = QByteArray("DAUD") + QByteArray(1920, 'x');
    QVERIFY(receiver.receive(data).isEmpty());
    QCOMPARE(rate, 0u);
    receiver.proxy.setOptions({});
    QVERIFY(receiver.stream->takeWritten().endsWith("CAOF"));
    receiver.proxy.setOptions({});
    QVERIFY(!receiver.stream->takeWritten().contains("CAOF"));
    QVERIFY(receiver.receive(data.chopped(1)).isEmpty());
    QVERIFY(receiver.receive(data + 'x').isEmpty());
    QCOMPARE(rate, 0u);

    LoopbackStream stream;
    HandlerEventQueue events;
    int opens = 0;
    Capture *input = nullptr;
    {
      Sender sender(undereferenceableClient(), &stream, &events, [&] {
        ++opens;
        auto source = std::make_unique<Capture>();
        input = source.get();
        return source;
      });
      QCOMPARE(opens, 0);
      sender.receive("CAOF");
      sender.receive("CAOF");
      QCOMPARE(opens, 1);
      std::array<float, 480> left{};
      std::array<float, 480> right{};
      left.fill(0.25f);
      right.fill(-0.5f);
      auto produce = [&] {
        input->buffer.push(left.data(), right.data(), 1, 480, 480);
        events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer));
        return stream.takeWritten();
      };
      auto message = produce();
      QCOMPARE(message.size(), 1924);
      QCOMPARE(receiver.receive(message), "CAAK");
      QCOMPARE(rate, 48000u);
      QCOMPARE(received, QByteArray::fromHex("002000c0").repeated(480));
      for (unsigned i = 1; i < kWindow; ++i)
        QCOMPARE(produce().size(), 1924);
      QVERIFY(produce().isEmpty());
      sender.receive("CAAK");
      QCOMPARE(produce().size(), 1924);
      sender.receive("CAST");
      QVERIFY(!events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer)));
      sender.receive("CAOF");
      QCOMPARE(opens, 1);
    }
    QVERIFY(!events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer)));
  }

  void disabledAndFailedPlayback()
  {
    const auto data = QByteArray("DAUD") + QByteArray(1764, 'x');
    Receiver disabled({});
    disabled.proxy.setOptions({});
    QVERIFY(!disabled.stream->takeWritten().contains("CAOF"));
    QVERIFY(disabled.receive(data).isEmpty());

    Receiver failed([](uint32_t) { return std::unique_ptr<Playback>{}; });
    failed.proxy.setOptions({});
    failed.stream->takeWritten();
    QCOMPARE(failed.receive(data), "CAST");
    QVERIFY(failed.receive(data).isEmpty());
    QVERIFY(!failed.stream->closed());
  }
};

QTEST_MAIN(AudioProtocolTests)
#include "AudioProtocolTests.moc"
