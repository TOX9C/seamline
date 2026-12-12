/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/AudioCapture.h"

#include "base/Log.h"
#include "client/MacAudioMix.h"
#include "common/MacAudioApps.h"
#include "deskflow/ipc/CoreIpc.h"

#include <chrono>
#include <thread>
#include <vector>

#import <CoreAudio/AudioHardwareTapping.h>
#import <CoreAudio/CATapDescription.h>
#import <CoreAudio/CoreAudio.h>
#import <Foundation/Foundation.h>

namespace deskflow::audio {
namespace {

using Routes = QMap<QString, QList<quint32>>;

Routes routesFor(const QMap<QString, int> &volumes)
{
  Routes routes;
  if (!volumes.isEmpty()) {
    const auto apps = macAudioApps();
    for (auto it = apps.cbegin(); it != apps.cend(); ++it) {
      if (volumes.contains(it.key()))
        routes.insert(it.key(), it->processes);
    }
  }
  return routes;
}

class API_AVAILABLE(macos(14.2)) TapDevice
{
public:
  TapDevice(CaptureBuffer &output, const Routes &routes)
      : m_output(output),
        m_routes(routes),
        m_levels(routes.size() + 1)
  {
  }

  ~TapDevice()
  {
    if (m_io) {
      AudioDeviceStop(m_device, m_io);
      AudioDeviceDestroyIOProcID(m_device, m_io);
    }
    if (m_device)
      AudioHardwareDestroyAggregateDevice(m_device);
    for (auto tap : m_taps)
      AudioHardwareDestroyProcessTap(tap);
  }

  void setLevels(const QMap<QString, int> &volumes)
  {
    size_t index = 1;
    for (auto it = m_routes.cbegin(); it != m_routes.cend(); ++it)
      m_levels[index++].percent = volumes.value(it.key(), 100);
  }

  OSStatus start()
  {
    NSMutableArray *excluded = [NSMutableArray array];
    NSMutableArray *groups = [NSMutableArray array];
    for (const auto &ids : std::as_const(m_routes)) {
      NSMutableArray *group = [NSMutableArray array];
      for (const auto id : ids)
        [group addObject:@(id)];
      [groups addObject:group];
      [excluded addObjectsFromArray:group];
    }

    NSMutableArray *taps = [NSMutableArray array];
    for (NSUInteger index = 0; index <= groups.count; ++index) {
      CATapDescription *description = index == 0
                                          ? [[CATapDescription alloc] initStereoGlobalTapButExcludeProcesses:excluded]
                                          : [[CATapDescription alloc] initStereoMixdownOfProcesses:groups[index - 1]];
      description.name = @"Seamline system audio";
      description.privateTap = YES;
      description.muteBehavior = CATapMutedWhenTapped;
      AudioObjectID tap = 0;
      const auto status = AudioHardwareCreateProcessTap(description, &tap);
      if (status != noErr)
        return status;
      m_taps.push_back(tap);
      [taps addObject:@{@kAudioSubTapUIDKey : description.UUID.UUIDString, @kAudioSubTapDriftCompensationKey : @YES}];
    }

    NSDictionary *properties = @{
      @kAudioAggregateDeviceNameKey : @"Seamline system audio",
      @kAudioAggregateDeviceUIDKey : NSUUID.UUID.UUIDString,
      @kAudioAggregateDeviceIsPrivateKey : @YES,
      @kAudioAggregateDeviceTapAutoStartKey : @YES,
      @kAudioAggregateDeviceTapListKey : taps
    };
    auto status = AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)properties, &m_device);
    if (status != noErr)
      return status;

    AudioStreamBasicDescription format{};
    UInt32 size = sizeof(format);
    const AudioObjectPropertyAddress address = {
        kAudioDevicePropertyStreamFormat, kAudioObjectPropertyScopeInput, kAudioObjectPropertyElementMain
    };
    status = AudioObjectGetPropertyData(m_device, &address, 0, nullptr, &size, &format);
    if (status != noErr)
      return status;
    if (format.mFormatID != kAudioFormatLinearPCM || !(format.mFormatFlags & kAudioFormatFlagIsFloat) ||
        format.mBitsPerChannel != 32 ||
        (format.mChannelsPerFrame != 2 && format.mChannelsPerFrame != 2 * m_levels.size()) ||
        (format.mSampleRate != 44100 && format.mSampleRate != 48000))
      return kAudioDeviceUnsupportedFormatError;
    // Some devices report only the first stream's format above. Verify all
    // stereo pairs before replacing a working tap with the new aggregate.
    if (m_levels.size() > 1) {
      const AudioObjectPropertyAddress layout = {
          kAudioDevicePropertyStreamConfiguration, kAudioObjectPropertyScopeInput, kAudioObjectPropertyElementMain
      };
      status = AudioObjectGetPropertyDataSize(m_device, &layout, 0, nullptr, &size);
      if (status != noErr || size < sizeof(AudioBufferList))
        return kAudioDeviceUnsupportedFormatError;
      std::vector<std::byte> storage(size);
      auto *buffers = reinterpret_cast<AudioBufferList *>(storage.data());
      status = AudioObjectGetPropertyData(m_device, &layout, 0, nullptr, &size, buffers);
      if (status != noErr)
        return status;
      unsigned channels = 0;
      for (unsigned i = 0; i < buffers->mNumberBuffers; ++i)
        channels += buffers->mBuffers[i].mNumberChannels;
      if (channels != m_levels.size() * 2)
        return kAudioDeviceUnsupportedFormatError;
    }
    m_packetFrames = static_cast<unsigned>(format.mSampleRate / 100);
    status = AudioDeviceCreateIOProcID(m_device, receive, this, &m_io);
    return status == noErr ? AudioDeviceStart(m_device, m_io) : status;
  }

  std::atomic<bool> active{false};

private:
  static OSStatus receive(
      AudioObjectID, const AudioTimeStamp *, const AudioBufferList *input, const AudioTimeStamp *, AudioBufferList *,
      const AudioTimeStamp *, void *context
  )
  {
    auto &device = *static_cast<TapDevice *>(context);
    if (input && device.active.load(std::memory_order_acquire))
      mixTaps(device.m_output, *input, device.m_levels, device.m_packetFrames);
    return noErr;
  }

  CaptureBuffer &m_output;
  Routes m_routes;
  std::vector<TapLevel> m_levels;
  std::vector<AudioObjectID> m_taps;
  AudioObjectID m_device = 0;
  AudioDeviceIOProcID m_io = nullptr;
  unsigned m_packetFrames = 0;
};

class API_AVAILABLE(macos(14.2)) MacCapture final : public Capture
{
public:
  ~MacCapture() override
  {
    m_stopping = true;
    if (m_worker.joinable())
      m_worker.join();
  }

  OSStatus start()
  {
    const auto levels = appVolumes();
    const auto routes = routesFor(levels);
    auto status = configure(routes, levels);
    if (status != noErr && !routes.isEmpty()) {
      // Keep the master control available if a selected process disappeared
      // during startup. The monitor will refresh the routes.
      status = configure({}, levels);
    }
    if (status == noErr)
      m_worker = std::thread([this] { monitor(); });
    return status;
  }

private:
  OSStatus configure(const Routes &routes, const QMap<QString, int> &levels)
  {
    auto next = std::make_unique<TapDevice>(buffer, routes);
    next->setLevels(levels);
    const auto status = next->start();
    if (status != noErr)
      return status;
    // Start the replacement muted before stopping the old device. Stop and
    // destroy the old IOProc before allowing another writer into the ring.
    m_device = std::move(next);
    m_device->active.store(true, std::memory_order_release);
    m_routes = routes;
    return noErr;
  }

  void monitor()
  {
    // Core Audio may block while reconfiguring a device. Keep that work
    // off both the audio callback and the keyboard/mouse protocol thread.
    QMap<QString, int> previous;
    bool failed = false;
    unsigned ticks = 0;
    while (!m_stopping) {
      std::this_thread::sleep_for(std::chrono::milliseconds(80));
      if (m_stopping)
        break;
      @autoreleasepool {
        const auto levels = appVolumes();
        const bool changed = levels != previous;
        if (!changed && ++ticks < 12)
          continue;
        ticks = 0;
        m_device->setLevels(levels);
        if (!changed || levels.keys() != previous.keys()) {
          const auto routes = routesFor(levels);
          const bool unavailable = routes != m_routes && configure(routes, levels) != noErr;
          if (unavailable != failed) {
            failed = unavailable;
            if (failed)
              LOG_WARN("could not reconfigure the Mac app mixer");
            ipcSendToClient("audioState", failed ? "mixerFailed" : "streaming");
          }
        }
        previous = levels;
      }
    }
  }

  Routes m_routes;
  std::unique_ptr<TapDevice> m_device;
  std::atomic<bool> m_stopping{false};
  std::thread m_worker;
};

} // namespace

std::unique_ptr<Capture> startCapture()
{
  @autoreleasepool {
    if (@available(macOS 14.2, *)) {
      auto capture = std::make_unique<MacCapture>();
      const auto status = capture->start();
      if (status == noErr)
        return capture;
      LOG_WARN(
          "could not capture system audio (%d), check macOS audio recording permission and output format",
          static_cast<int>(status)
      );
    }
    return nullptr;
  }
}

} // namespace deskflow::audio
