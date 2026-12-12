/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Audio.h"

#include <functional>
#include <memory>

namespace deskflow::audio {

class Playback
{
public:
  virtual ~Playback() = default;
  virtual bool play(const Packet &packet) = 0;
};

using PlaybackFactory = std::function<std::unique_ptr<Playback>(uint32_t)>;
std::unique_ptr<Playback> openPlayback(uint32_t rate);
std::unique_ptr<Playback> openMicrophone(uint32_t rate);

} // namespace deskflow::audio
