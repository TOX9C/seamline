/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Audio.h"

#include <QString>
#include <functional>
#include <memory>

namespace deskflow::audio {

class Capture
{
public:
  virtual ~Capture() = default;
  CaptureBuffer buffer;
  std::atomic<bool> failed{false};
};

using CaptureFactory = std::function<std::unique_ptr<Capture>()>;
std::unique_ptr<Capture> startCapture();
using MicrophoneFactory = std::function<std::shared_ptr<Capture>(const QString &)>;
std::shared_ptr<Capture> startMicrophone(const QString &device);

} // namespace deskflow::audio
