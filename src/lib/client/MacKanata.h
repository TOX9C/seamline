/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */
#pragma once

#include "deskflow/PhysicalKeyboard.h"

#include <functional>
#include <memory>

class IEventQueue;
class IPlatformComputer;
class NetworkAddress;
class QString;

namespace deskflow::keyboard {

using PostKey = std::function<void(uint16_t, bool)>;

std::unique_ptr<PhysicalKeyboard> openKanata(IEventQueue *, IPlatformComputer *, const NetworkAddress &);
std::unique_ptr<PhysicalKeyboard> loadKanata(IEventQueue *, const QString &path, PostKey);

} // namespace deskflow::keyboard
