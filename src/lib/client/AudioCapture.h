/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Audio.h"

#include <functional>
#include <memory>

namespace deskflow::audio {

class Capture
{
public:
  virtual ~Capture() = default;
  CaptureBuffer buffer;
};

using CaptureFactory = std::function<std::unique_ptr<Capture>()>;
std::unique_ptr<Capture> startCapture();

} // namespace deskflow::audio
