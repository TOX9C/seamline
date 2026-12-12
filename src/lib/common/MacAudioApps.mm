/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "common/MacAudioApps.h"

#import <CoreAudio/CoreAudio.h>
#import <Foundation/Foundation.h>

#include <algorithm>
#include <libproc.h>
#include <mutex>
#include <unistd.h>

namespace deskflow::audio {
namespace {
template <class T> T property(AudioObjectID object, AudioObjectPropertySelector selector)
{
  AudioObjectPropertyAddress address{selector, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
  T value{};
  UInt32 size = sizeof(value);
  if (AudioObjectGetPropertyData(object, &address, 0, nullptr, &size, &value) != noErr)
    return {};
  return value;
}

} // namespace

QMap<QString, MacAudioApp> macAudioApps()
{
  QMap<QString, MacAudioApp> result;
  @autoreleasepool {
    if (@available(macOS 14.2, *)) {
      const AudioObjectPropertyAddress address{
          kAudioHardwarePropertyProcessObjectList, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
      };
      UInt32 size = 0;
      if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &address, 0, nullptr, &size) != noErr || !size)
        return {};
      QList<AudioObjectID> objects(size / sizeof(AudioObjectID));
      if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, objects.data()) != noErr)
        return {};
      objects.resize(size / sizeof(AudioObjectID));
      std::sort(objects.begin(), objects.end());
      for (const auto object : objects) {
        const auto pid = property<pid_t>(object, kAudioProcessPropertyPID);
        if (pid <= 0 || pid == getpid())
          continue;
        char executable[PROC_PIDPATHINFO_MAXSIZE];
        if (proc_pidpath(pid, executable, sizeof(executable)) <= 0)
          continue;
        NSString *path = [NSString stringWithUTF8String:executable];
        if (!path)
          continue;
        // Chromium and Electron render in processes nested in the main .app.
        NSRange range = [path rangeOfString:@".app/"];
        if (range.location == NSNotFound)
          continue;
        path = [path substringToIndex:range.location + 4];
        NSString *bundle = [NSBundle bundleWithPath:path].bundleIdentifier;
        if (!bundle.length || [bundle hasPrefix:@"io.github.tox9c.seamline"])
          continue;
        auto &entry = result[QString::fromNSString(bundle)];
        entry.name = QString::fromNSString(path.lastPathComponent.stringByDeletingPathExtension);
        entry.processes.append(object);
        entry.playing |= property<UInt32>(object, kAudioProcessPropertyIsRunningOutput) != 0;
      }
    }
  }
  return result;
}

namespace {
std::mutex volumeMutex;
QMap<QString, int> volumes;
} // namespace

void setAppVolumes(const QMap<QString, int> &levels)
{
  std::lock_guard lock(volumeMutex);
  volumes = levels;
}

QMap<QString, int> appVolumes()
{
  std::lock_guard lock(volumeMutex);
  return volumes;
}
} // namespace deskflow::audio
