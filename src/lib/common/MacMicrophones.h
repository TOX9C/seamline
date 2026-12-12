/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QList>
#include <QString>

#include <functional>

namespace deskflow::audio {
struct Microphone
{
  QString id;
  QString name;
  bool operator==(const Microphone &) const = default;
};

QList<Microphone> microphones();
void requestMicrophoneAccess(std::function<void(bool)> completed);
} // namespace deskflow::audio
