/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "common/MacMicrophones.h"

#import <AVFoundation/AVFoundation.h>

namespace deskflow::audio {
QList<Microphone> microphones()
{
  QList<Microphone> devices;
  @autoreleasepool {
    if (@available(macOS 14.0, *)) {
      auto *discovery = [AVCaptureDeviceDiscoverySession
          discoverySessionWithDeviceTypes:@[ AVCaptureDeviceTypeMicrophone, AVCaptureDeviceTypeExternal ]
                                mediaType:AVMediaTypeAudio
                                 position:AVCaptureDevicePositionUnspecified];
      NSString *preferred = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeAudio].uniqueID;
      for (AVCaptureDevice *device in discovery.devices) {
        if (!device.connected || !device.uniqueID.length)
          continue;
        Microphone mic{QString::fromNSString(device.uniqueID), QString::fromNSString(device.localizedName)};
        if ([device.uniqueID isEqualToString:preferred])
          devices.prepend(mic);
        else
          devices.append(mic);
      }
    }
  }
  return devices;
}

void requestMicrophoneAccess(std::function<void(bool)> completed)
{
  [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio
                           completionHandler:^(BOOL granted) {
                             dispatch_async(dispatch_get_main_queue(), ^{
                               completed(granted);
                             });
                           }];
}
} // namespace deskflow::audio
