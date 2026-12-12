/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/AudioCapture.h"

#import <AVFoundation/AVFoundation.h>

@interface SeamlineMicDelegate : NSObject <AVCaptureAudioDataOutputSampleBufferDelegate>
@property(nonatomic, assign) deskflow::audio::CaptureBuffer *buffer;
@end

@implementation SeamlineMicDelegate
- (void)captureOutput:(AVCaptureOutput *)output
    didOutputSampleBuffer:(CMSampleBufferRef)sample
           fromConnection:(AVCaptureConnection *)connection
{
  const auto *format = CMAudioFormatDescriptionGetStreamBasicDescription(CMSampleBufferGetFormatDescription(sample));
  if (!format || format->mFormatID != kAudioFormatLinearPCM || !(format->mFormatFlags & kAudioFormatFlagIsFloat) ||
      format->mChannelsPerFrame != 1 || format->mBytesPerFrame != sizeof(float) || format->mSampleRate != 48000)
    return;
  auto *block = CMSampleBufferGetDataBuffer(sample);
  if (!block)
    return;
  std::array<float, deskflow::audio::kMaxFrames> samples;
  const auto length = CMBlockBufferGetDataLength(block);
  for (size_t offset = 0; offset < length; offset += sizeof(samples)) {
    const auto bytes = std::min(length - offset, sizeof(samples));
    if (CMBlockBufferCopyDataBytes(block, offset, bytes, samples.data()) != noErr)
      return;
    // Duplicate mono into both channels of the existing stereo transport.
    self.buffer->push(samples.data(), samples.data(), 1, bytes / sizeof(float), deskflow::audio::kMaxFrames);
  }
}
@end

namespace deskflow::audio {
namespace {
class MacMicrophone final : public Capture
{
public:
  ~MacMicrophone() override
  {
    @autoreleasepool {
      [m_output setSampleBufferDelegate:nil queue:nullptr];
      [m_session stopRunning];
      // Drain callbacks before releasing the capture buffer they reference.
      dispatch_sync(m_queue, ^{});
    }
  }

  std::atomic<bool> cancelled{false};

  bool start(const QString &id)
  {
    m_session = [AVCaptureSession new];
    m_output = [AVCaptureAudioDataOutput new];
    m_delegate = [SeamlineMicDelegate new];
    if (id.isEmpty() ||
        [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio] != AVAuthorizationStatusAuthorized)
      return false;
    // Bind one device without changing the system input or taking exclusive access.
    AVCaptureDevice *device = [AVCaptureDevice deviceWithUniqueID:id.toNSString()];
    if (!device.connected || ![device hasMediaType:AVMediaTypeAudio])
      return false;
    auto *input = [AVCaptureDeviceInput deviceInputWithDevice:device error:nil];
    if (!input || ![m_session canAddInput:input])
      return false;
    [m_session addInput:input];
    m_output.audioSettings = @{
      AVFormatIDKey : @(kAudioFormatLinearPCM),
      AVSampleRateKey : @48000,
      AVNumberOfChannelsKey : @1,
      AVLinearPCMBitDepthKey : @32,
      AVLinearPCMIsFloatKey : @YES,
      AVLinearPCMIsBigEndianKey : @NO,
      AVLinearPCMIsNonInterleaved : @NO
    };
    m_delegate.buffer = &buffer;
    [m_output setSampleBufferDelegate:m_delegate queue:m_queue];
    if (![m_session canAddOutput:m_output])
      return false;
    [m_session addOutput:m_output];
    if (cancelled)
      return false;
    [m_session startRunning];
    return m_session.running;
  }

private:
  dispatch_queue_t m_queue = dispatch_queue_create("seamline.microphone", DISPATCH_QUEUE_SERIAL);
  AVCaptureSession *m_session = nil;
  AVCaptureAudioDataOutput *m_output = nil;
  SeamlineMicDelegate *m_delegate = nil;
};
} // namespace

std::shared_ptr<Capture> startMicrophone(const QString &device)
{
  // Serialize session construction, start and teardown away from the input
  // thread. Dropping a queued selection cancels it. A start already in flight
  // can finish safely, but its buffer is detached from the sender immediately.
  static dispatch_queue_t sessions = dispatch_queue_create("seamline.microphone.sessions", DISPATCH_QUEUE_SERIAL);
  auto *mic = new MacMicrophone;
  const QString id = device;
  dispatch_async(sessions, ^{
    @autoreleasepool {
      if (!mic->cancelled && !mic->start(id))
        mic->failed = true;
    }
  });
  // Deletion always runs after the start block and before the next device
  // starts. Neither block accesses the connection or its event queue.
  return std::shared_ptr<Capture>(mic, [](MacMicrophone *retired) {
    retired->cancelled = true;
    dispatch_async(sessions, ^{
      delete retired;
    });
  });
}
} // namespace deskflow::audio
