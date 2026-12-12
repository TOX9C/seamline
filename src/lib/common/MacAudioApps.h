/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QList>
#include <QMap>
#include <QString>

namespace deskflow::audio {

struct MacAudioApp
{
  QString name;
  QList<quint32> processes;
  bool playing = false;
};

// Keyed by the enclosing application's bundle ID, including nested audio helpers.
QMap<QString, MacAudioApp> macAudioApps();

void setAppVolumes(const QMap<QString, int> &levels);
QMap<QString, int> appVolumes();
} // namespace deskflow::audio
