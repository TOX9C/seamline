/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ProtocolTestHelpers.h"
#include "base/Log.h"
#include "client/ServerProxy1_12.h"
#include "deskflow/ipc/CoreIpcServer.h"
#include "server/ClientProxy1_12.h"
#include "server/WindowsPlaybackQueue.h"

#ifdef Q_OS_MACOS
#include "client/MacAudioMix.h"
#endif

#include <QScopeGuard>
#include <QTest>

#include <cmath>
#include <deque>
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

class DualSender : public ServerProxy1_12
{
public:
  using ServerProxy1_12::ServerProxy1_12;
  void receive(const char *code)
  {
    parseMessage(reinterpret_cast<const uint8_t *>(code));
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
  ClientProxy1_12 proxy;

  explicit Receiver(PlaybackFactory playback, PlaybackFactory mic = {}, bool authenticated = true)
      : proxy("Mac", stream, undereferenceableServer(), &events, std::move(playback), authenticated, std::move(mic))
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
  void init()
  {
    MicrophoneListener::update({"pc", "built-in", true, "pc", true});
  }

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

  void packetVolume()
  {
    for (const auto frames : {441, 480}) {
      Packet packet;
      packet.size = frames * kFrameBytes;
      const auto pcm = QByteArray::fromHex("0080fc7f").repeated(frames);
      auto bytes = [&](const Packet &p) { return QByteArray(reinterpret_cast<const char *>(p.data.data()), p.size); };
      std::memcpy(packet.data.data(), pcm.data(), pcm.size());
      Volume send;
      Volume play;
      Volume mute;
      auto copy = packet;
      mute.apply(copy, -1);
      QCOMPARE(bytes(copy), QByteArray(pcm.size(), 0));
      send.apply(packet, 50);
      play.apply(packet, 50);
      QCOMPARE(bytes(packet), QByteArray::fromHex("00e0ff1f").repeated(frames));
      auto ramp = packet;
      play.apply(ramp, 0);
      QVERIFY(bytes(ramp).left(4) != QByteArray(4, 0));
      QCOMPARE(bytes(ramp).right(4), QByteArray(4, 0));
      Volume full;
      full.apply(packet, 150);
      QCOMPARE(bytes(packet), QByteArray::fromHex("00e0ff1f").repeated(frames));
    }
  }

#ifdef Q_OS_MACOS
  void mixAppAudio()
  {
    // A stereo mix for all other apps plus two separately controlled apps.
    std::array<TapLevel, 3> levels;
    levels[1].percent = 50;
    levels[2].percent = 0;
    std::array<float, 480 * 6> samples{};
    for (unsigned i = 0; i < samples.size(); i += 6) {
      samples[i] = .25f;
      samples[i + 1] = -.25f;
      samples[i + 2] = .5f;
      samples[i + 3] = -.5f;
      samples[i + 4] = 1;
      samples[i + 5] = 1;
    }
    AudioBufferList input{1, {{6, sizeof(samples), samples.data()}}};
    CaptureBuffer output;
    QVERIFY(mixTaps(output, input, levels, 480));
    Packet packet;
    QVERIFY(output.pop(packet));
    QCOMPARE(
        QByteArray(reinterpret_cast<const char *>(packet.data.data()), packet.size),
        QByteArray::fromHex("004000c0").repeated(480)
    );
    input.mBuffers[0].mNumberChannels = 2;
    QVERIFY(!mixTaps(output, input, levels, 480));
    QVERIFY(!output.pop(packet));
  }

  void mixSeparateBuffers()
  {
    std::array<TapLevel, 2> levels;
    levels[1].percent = 25;
    std::array<float, 441> left, right;
    std::array<float, 882> stereo;
    stereo.fill(.25f);
    left.fill(1);
    right.fill(-1);
    alignas(AudioBufferList) std::array<std::byte, sizeof(AudioBufferList) + 2 * sizeof(AudioBuffer)> storage{};
    auto &input = *reinterpret_cast<AudioBufferList *>(storage.data());
    input.mNumberBuffers = 3;
    input.mBuffers[0] = {2, sizeof(stereo), stereo.data()};
    input.mBuffers[1] = {1, sizeof(left), left.data()};
    input.mBuffers[2] = {1, sizeof(right), right.data()};
    CaptureBuffer output;
    QVERIFY(mixTaps(output, input, levels, 441));
    Packet packet;
    QVERIFY(output.pop(packet));
    QCOMPARE(
        QByteArray(reinterpret_cast<const char *>(packet.data.data()), packet.size),
        QByteArray::fromHex("00400000").repeated(441)
    );
    levels[1].percent = 0;
    QVERIFY(mixTaps(output, input, levels, 441));
    QVERIFY(output.pop(packet));
    QCOMPARE(
        QByteArray(reinterpret_cast<const char *>(packet.data.data()), packet.size).right(4),
        QByteArray::fromHex("00200020")
    );
  }
#endif

  void windowsPlaybackJitter()
  {
    WindowsPlaybackQueue queue;
    QCOMPARE(WindowsPlaybackQueue::kPrime, 6u);
    for (unsigned i = 0; i < WindowsPlaybackQueue::kPrime; ++i) {
      const auto packet = queue.reserve();
      QVERIFY(packet);
      QCOMPARE(packet->index, i);
      QCOMPARE(packet->pauseBeforeWrite, i == 0);
      QCOMPARE(packet->startAfterWrite, i + 1 == WindowsPlaybackQueue::kPrime);
    }

    // Four delayed packets arrive together. Playback still has two left.
    // Repeat across slot wraparound without pausing or restarting.
    for (unsigned i = 0; i < 100; ++i) {
      for (unsigned j = 0; j < 4; ++j)
        queue.complete((4 * i + j) % WindowsPlaybackQueue::kCapacity);
      for (unsigned j = 0; j < 4; ++j) {
        const auto packet = queue.reserve();
        QVERIFY(packet);
        QCOMPARE(packet->index, (WindowsPlaybackQueue::kPrime + 4 * i + j) % WindowsPlaybackQueue::kCapacity);
        QVERIFY(!packet->pauseBeforeWrite);
        QVERIFY(!packet->startAfterWrite);
      }
    }
  }

  void windowsPlaybackOverloadAndRecovery()
  {
    WindowsPlaybackQueue queue;
    // The device can retain the initial buffers while a whole window arrives.
    for (unsigned i = 0; i < WindowsPlaybackQueue::kPrime + kWindow; ++i)
      QVERIFY(queue.reserve());
    QVERIFY(!queue.reserve());
    queue.complete(0);
    const auto next = queue.reserve();
    QVERIFY(next);
    QCOMPARE(next->index, 0u);
    QVERIFY(!next->pauseBeforeWrite);
    QVERIFY(!next->startAfterWrite);
    QVERIFY(!queue.reserve());

    // A longer interruption drains every buffer, including the wrapped slot.
    for (unsigned i = 1; i < WindowsPlaybackQueue::kCapacity; ++i)
      queue.complete(i);
    queue.complete(0);
    for (unsigned i = 0; i < WindowsPlaybackQueue::kPrime; ++i) {
      const auto packet = queue.reserve();
      QVERIFY(packet);
      QCOMPARE(packet->pauseBeforeWrite, i == 0);
      QCOMPARE(packet->startAfterWrite, i + 1 == WindowsPlaybackQueue::kPrime);
    }
  }

  // The two sound cards never run at exactly the same speed. Without
  // correction the slower side eventually drops or runs out of audio.
  void windowsPlaybackClockDrift_data()
  {
    QTest::addColumn<double>("ppm");
    QTest::newRow("fast sender") << 200.0;
    QTest::newRow("matched") << 0.0;
    QTest::newRow("slow sender") << -200.0;
  }

  void windowsPlaybackClockDrift()
  {
    QFETCH(double, ppm);
    WindowsPlaybackQueue queue;
    std::deque<std::pair<unsigned, double>> device;
    unsigned dropped = 0;
    unsigned drained = 0;
    unsigned corrected = 0;
    bool playing = false;
    // Ten minutes of packets, delivered in pairs as the Mac often does.
    for (unsigned i = 0; i < 60000; ++i) {
      if (i % 2 == 0 && playing) {
        double elapsed = 960 / (1 + ppm / 1e6);
        while (!device.empty() && elapsed >= device.front().second) {
          elapsed -= device.front().second;
          queue.complete(device.front().first);
          device.pop_front();
        }
        if (!device.empty())
          device.front().second -= elapsed;
      }
      const auto packet = queue.reserve();
      if (!packet) {
        ++dropped;
        continue;
      }
      if (packet->pauseBeforeWrite) {
        ++drained;
        playing = false;
      }
      playing |= packet->startAfterWrite;
      corrected += packet->adjustFrames != 0;
      QVERIFY(std::abs(packet->adjustFrames) <= 1);
      device.emplace_back(packet->index, 480 + packet->adjustFrames);
    }
    QCOMPARE(dropped, 0u);
    QCOMPARE(drained, 1u); // Only the initial fill.
    QVERIFY(device.size() >= 4 && device.size() <= 9);
    if (ppm == 0)
      QCOMPARE(corrected, 0u);
  }

  void adjustPacketLength()
  {
    for (const int frames : {441, 480}) {
      for (const int adjust : {-1, 0, 1}) {
        Packet packet;
        packet.size = frames * kFrameBytes;
        auto wave = [](double at) { return 20000 * std::sin(at * 0.13); };
        std::array<int16_t, 2 * kMaxFrames> input{};
        for (int i = 0; i < frames; ++i) {
          input[2 * i] = static_cast<int16_t>(wave(i));
          input[2 * i + 1] = i % 2 ? 32767 : -32768;
        }
        std::memcpy(packet.data.data(), input.data(), packet.size);
        AdjustedPacket output{};
        const auto size = adjustLength(packet, adjust, output);
        QCOMPARE(size, (frames + adjust) * kFrameBytes);
        std::array<int16_t, 2 * (kMaxFrames + 1)> samples{};
        std::memcpy(samples.data(), output.data(), size);
        const int last = frames + adjust - 1;
        // Matching ends keep the joins with the neighbouring packets smooth.
        QCOMPARE(samples[0], input[0]);
        QCOMPARE(samples[1], input[1]);
        QCOMPARE(samples[2 * last], input[2 * (frames - 1)]);
        QCOMPARE(samples[2 * last + 1], input[2 * (frames - 1) + 1]);
        for (int i = 0; i <= last; ++i)
          QVERIFY(std::abs(samples[2 * i] - wave(i * (frames - 1.0) / last)) < 40);
      }
    }
  }

  void lateAcknowledgementsKeepAudio()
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
    std::array<float, 480> samples{};
    auto tick = [&] {
      input->buffer.push(samples.data(), samples.data(), 1, 480, 480);
      events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer));
      return stream.takeWritten().size();
    };
    // A busy link can hold acknowledgements for longer than the 60 ms buffer.
    for (unsigned i = 0; i < kSendWindow; ++i)
      QCOMPARE(tick(), 1924);
    // A receiver that stops answering still cannot grow the socket queue.
    QCOMPARE(tick(), 0);
    sender.receive("CAAK");
    QCOMPARE(tick(), 1924);
  }

  void silencePausesSystemAudio()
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
    std::array<float, 480> samples{};
    auto tick = [&] {
      input->buffer.push(samples.data(), samples.data(), 1, 480, 480);
      events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer));
      const auto size = stream.takeWritten().size();
      if (size)
        sender.receive("CAAK");
      return size;
    };
    for (unsigned i = 0; i < kSilenceHold; ++i)
      QCOMPARE(tick(), 1924);
    for (unsigned i = 0; i < 300; ++i)
      QCOMPARE(tick(), 0);

    // The first audible packet goes out at once, even with one quiet sample.
    samples[479] = 1 / 32768.f;
    QCOMPARE(tick(), 1924);

    // A short gap in playback is sent in full.
    samples[479] = 0;
    for (unsigned i = 0; i < kSilenceHold; ++i)
      QCOMPARE(tick(), 1924);
    QCOMPARE(tick(), 0);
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

      // Adjust both ends on the same connection. After one packet the ramps
      // have settled, with one half of the level applied at each end.
      const auto restore = qScopeGuard([] {
        sendVolume = 100;
        playbackVolume = 100;
      });
      sendVolume = 50;
      playbackVolume = 50;
      QCOMPARE(receiver.receive(produce()), "CAAK");
      received.clear();
      const auto quieter = produce();
      QCOMPARE(quieter.mid(4), QByteArray::fromHex("001000e0").repeated(480));
      QCOMPARE(receiver.receive(quieter), "CAAK");
      QCOMPARE(received, QByteArray::fromHex("000800f0").repeated(480));
      for (unsigned i = 3; i < kSendWindow; ++i)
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

  void microphoneAndSystemAudio()
  {
    QByteArray speakers, cable;
    Receiver receiver(
        [&](uint32_t) { return std::make_unique<Output>(speakers); },
        [&](uint32_t) { return std::make_unique<Output>(cable); }
    );
    const auto data = QByteArray("DMIC") + QByteArray(1920, 'm');
    QVERIFY(receiver.receive(data).isEmpty());
    receiver.proxy.setOptions({});
    QVERIFY(receiver.stream->takeWritten().endsWith("CAOFCMOF"));
    receiver.proxy.setOptions({});
    QVERIFY(!receiver.stream->takeWritten().contains("CMOF"));

    auto setPlayback = [&](bool enabled) {
      AudioSettingsListener::update({"pc", "built-in", true, "pc", enabled});
      QVERIFY(receiver.events.dispatchEvent(Event(EventTypes::AudioSettingsChanged, &receiver.proxy)));
    };
    setPlayback(false);
    QCOMPARE(receiver.stream->takeWritten(), "CAST");
    QVERIFY(!receiver.stream->closed());
    setPlayback(true);
    QCOMPARE(receiver.stream->takeWritten(), "CAOF");

    QVERIFY(receiver.receive(data.chopped(1)).isEmpty());
    QVERIFY(cable.isEmpty());

    LoopbackStream stream;
    HandlerEventQueue events;
    const auto source = [] {
      auto capture = std::make_unique<Capture>();
      std::array<float, 480> samples;
      samples.fill(.5f);
      for (unsigned i = 0; i < kWindow; ++i)
        capture->buffer.push(samples.data(), samples.data(), 1, 480, 480);
      return capture;
    };
    const auto restore = qScopeGuard([] {
      sendVolume = 100;
      playbackVolume = 100;
    });
    sendVolume = playbackVolume = 0;
    DualSender sender(
        undereferenceableClient(), &stream, &events, source, {}, [&](const QString &) { return source(); }, "pc"
    );
    sender.receive("CAOF");
    sender.receive("CMOF");
    sender.receive("CMOF");
    QVERIFY(events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer)));
    const auto audio = stream.takeWritten();
    QCOMPARE(audio.size(), 1924 * kWindow);
    QCOMPARE(receiver.receive(audio.left(1924)), "CAAK");
    QCOMPARE(speakers, QByteArray(1920, 0));
    QVERIFY(cable.isEmpty());
    QVERIFY(events.dispatchEvent(Event(EventTypes::Timer, &events.secondAudioTimer)));
    const auto mic = stream.takeWritten();
    QCOMPARE(mic.size(), 1924 * kWindow);
    QCOMPARE(receiver.receive(mic.left(1924)), "CMAK");
    QCOMPARE(cable, QByteArray::fromHex("00400040").repeated(480));
    sender.receive("CMAK");
    sender.receive("CMST");
    QVERIFY(!events.dispatchEvent(Event(EventTypes::Timer, &events.secondAudioTimer)));
    QVERIFY(events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer)));
    QVERIFY(receiver.receive("CMST").isEmpty());
    QCOMPARE(receiver.receive(data), "CMAK");
    QCOMPARE(receiver.receive(audio.left(1924)), "CAAK");
  }

  void liveMicrophoneSelection()
  {
    MicrophoneListener::update({{}, "built-in", true});
    LoopbackStream stream;
    HandlerEventQueue events;
    QStringList opened;
    std::shared_ptr<Capture> active;
    auto open = [&](const QString &device) {
      opened.append(device);
      active = std::make_shared<Capture>();
      return active;
    };
    DualSender sender(undereferenceableClient(), &stream, &events, {}, {}, open, "pc");
    auto change = [&](const QString &target, const QString &device) {
      events.added.clear();
      MicrophoneListener::update({target, device, true});
      QCOMPARE(events.added.size(), 1u);
      QCOMPARE(events.added.front(), EventTypes::MicrophoneChanged);
      QVERIFY(events.dispatchEvent(Event(EventTypes::MicrophoneChanged, &sender)));
    };
    auto tick = [&] { return events.dispatchEvent(Event(EventTypes::Timer, &events.audioTimer)); };
    auto queue = [](const std::shared_ptr<Capture> &capture, float value) {
      std::array<float, 480> samples;
      samples.fill(value);
      capture->buffer.push(samples.data(), samples.data(), 1, 480, 480);
    };

    sender.receive("CMOF");
    change({}, "usb");
    change("other", "usb");
    QVERIFY(opened.isEmpty());
    QVERIFY(!tick());
    change("pc", "built-in");
    sender.receive("CMOF");
    QCOMPARE(opened, QStringList({"built-in"}));
    const auto previous = active;
    for (unsigned i = 0; i < kSendWindow; ++i) {
      queue(previous, .5f);
      QVERIFY(tick());
    }
    QCOMPARE(stream.takeWritten().size(), kSendWindow * 1924);
    change("pc", "usb");
    QCOMPARE(opened, QStringList({"built-in", "usb"}));
    queue(previous, .5f);
    queue(active, .25f);
    QVERIFY(tick());
    QVERIFY(stream.takeWritten().isEmpty()); // the previous window is still full
    sender.receive("CMAK");
    queue(active, .25f);
    QVERIFY(tick());
    QCOMPARE(stream.takeWritten(), QByteArray("DMIC") + QByteArray::fromHex("00200020").repeated(480));

    change({}, "usb");
    QCOMPARE(stream.takeWritten(), "CMST");
    QVERIFY(!tick());
    for (unsigned i = 0; i < kSendWindow; ++i)
      sender.receive("CMAK");
    change("pc", "usb");
    QVERIFY(tick());
    sender.receive("CMST");
    QVERIFY(!tick());
    change("pc", "built-in");
    QVERIFY(!tick());
    sender.receive("CMOF");
    QVERIFY(tick());
    QCOMPARE(opened, QStringList({"built-in", "usb", "usb", "built-in"}));
    change("other", "built-in");
    QCOMPARE(stream.takeWritten(), "CMST");
    QVERIFY(!tick());
    QVERIFY(!stream.closed());
  }

  void liveMicrophoneReceiver()
  {
    MicrophoneListener::update({});
    QByteArray cable;
    Receiver receiver({}, [&](uint32_t) { return std::make_unique<Output>(cable); });
    auto change = [&](bool enabled) {
      MicrophoneListener::update({{}, {}, enabled});
      QVERIFY(receiver.events.dispatchEvent(Event(EventTypes::MicrophoneChanged, &receiver.proxy)));
    };
    const auto data = QByteArray("DMIC") + QByteArray(1920, 'm');
    change(true);
    QVERIFY(receiver.stream->takeWritten().isEmpty()); // still awaiting admission
    change(false);
    receiver.proxy.setOptions({});
    QVERIFY(!receiver.stream->takeWritten().contains("CMOF"));
    QVERIFY(receiver.receive(data).isEmpty());
    change(true);
    QCOMPARE(receiver.stream->takeWritten(), "CMOF");
    QCOMPARE(receiver.receive(data), "CMAK");
    change(false);
    QCOMPARE(receiver.stream->takeWritten(), "CMST");
    QVERIFY(receiver.receive(data).isEmpty());
    receiver.proxy.mouseMove(100, 200);
    QCOMPARE(receiver.stream->takeWritten(), QByteArray::fromHex("444d4d56006400c8"));
    change(true);
    QCOMPARE(receiver.stream->takeWritten(), "CMOF");
    QCOMPARE(receiver.receive(data), "CMAK");
    QCOMPARE(cable.size(), 3840);
    QVERIFY(!receiver.stream->closed());
  }

  void microphoneConsentAndFailure()
  {
    const auto data = QByteArray("DMIC") + QByteArray(1920, 'm');
    int opens = 0;
    auto failed = [&](uint32_t) {
      ++opens;
      return std::unique_ptr<Playback>{};
    };
    Receiver untrusted({}, failed, false);
    untrusted.proxy.setOptions({});
    QVERIFY(!untrusted.stream->takeWritten().contains("CMOF"));
    QVERIFY(untrusted.receive(data).isEmpty());
    QCOMPARE(opens, 0);
    Receiver receiver({}, failed);
    receiver.proxy.setOptions({});
    const auto offer = receiver.stream->takeWritten();
    QVERIFY(offer.endsWith("CMOF") && !offer.contains("CAOF"));
    QCOMPARE(receiver.receive(data), "CMST");
    QVERIFY(receiver.receive(data).isEmpty());
    QCOMPARE(opens, 1);
    QVERIFY(!receiver.stream->closed());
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
