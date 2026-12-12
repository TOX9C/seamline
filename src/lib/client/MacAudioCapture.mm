/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/AudioCapture.h"

#include "base/Log.h"

#import <CoreAudio/AudioHardwareTapping.h>
#import <CoreAudio/CATapDescription.h>
#import <CoreAudio/CoreAudio.h>
#import <Foundation/Foundation.h>

namespace deskflow::audio {
namespace {

class API_AVAILABLE(macos(14.2)) MacCapture final : public Capture
{
public:
  ~MacCapture() override
  {
    if (m_io) {
      AudioDeviceStop(m_device, m_io);
      AudioDeviceDestroyIOProcID(m_device, m_io);
    }
    if (m_device)
      AudioHardwareDestroyAggregateDevice(m_device);
    if (m_tap)
      AudioHardwareDestroyProcessTap(m_tap);
  }

  OSStatus start()
  {
    CATapDescription *description = [[CATapDescription alloc] initStereoGlobalTapButExcludeProcesses:@[]];
    description.name = @"Seamline system audio";
    description.privateTap = YES;
    // Let Core Audio restore the original route when the tap stops, even if
    // the core exits unexpectedly. Never change the system volume or device.
    description.muteBehavior = CATapMutedWhenTapped;
    auto status = AudioHardwareCreateProcessTap(description, &m_tap);
    if (status != noErr)
      return status;

    NSDictionary *properties = @{
      @kAudioAggregateDeviceNameKey : description.name,
      @kAudioAggregateDeviceUIDKey : NSUUID.UUID.UUIDString,
      @kAudioAggregateDeviceIsPrivateKey : @YES,
      @kAudioAggregateDeviceTapAutoStartKey : @YES,
      @kAudioAggregateDeviceTapListKey : @[
        @{@kAudioSubTapUIDKey : description.UUID.UUIDString,
          @kAudioSubTapDriftCompensationKey : @YES}
      ]
    };
    status = AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)properties, &m_device);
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
        format.mBitsPerChannel != 32 || format.mChannelsPerFrame != 2 ||
        (format.mSampleRate != 44100 && format.mSampleRate != 48000))
      return kAudioDeviceUnsupportedFormatError;
    m_packetFrames = static_cast<unsigned>(format.mSampleRate / 100);
    status = AudioDeviceCreateIOProcID(m_device, receive, this, &m_io);
    return status == noErr ? AudioDeviceStart(m_device, m_io) : status;
  }

private:
  static OSStatus receive(
      AudioObjectID, const AudioTimeStamp *, const AudioBufferList *input, const AudioTimeStamp *, AudioBufferList *,
      const AudioTimeStamp *, void *context
  )
  {
    auto &capture = *static_cast<MacCapture *>(context);
    if (!input || !input->mNumberBuffers)
      return noErr;
    const auto &first = input->mBuffers[0];
    const auto *left = static_cast<const float *>(first.mData);
    if (!left)
      return noErr;
    if (first.mNumberChannels == 2) {
      capture.buffer.push(left, left + 1, 2, first.mDataByteSize / (2 * sizeof(float)), capture.m_packetFrames);
    } else if (first.mNumberChannels == 1 && input->mNumberBuffers == 2) {
      const auto &second = input->mBuffers[1];
      if (second.mData && second.mNumberChannels == 1 && second.mDataByteSize == first.mDataByteSize)
        capture.buffer.push(
            left, static_cast<const float *>(second.mData), 1, first.mDataByteSize / sizeof(float),
            capture.m_packetFrames
        );
    }
    return noErr;
  }

  AudioObjectID m_tap = 0;
  AudioObjectID m_device = 0;
  AudioDeviceIOProcID m_io = nullptr;
  unsigned m_packetFrames = 0;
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
