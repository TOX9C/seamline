/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <optional>

namespace deskflow::gui::update {

enum class Platform
{
  Unsupported,
  WindowsX64,
  MacArm64
};
enum class Phase
{
  Idle,
  Checking,
  UpToDate,
  Available,
  Downloading,
  Installing,
  Restarting,
  Failed
};

struct Build
{
  QString commit;
  qint64 number;
};

struct Asset
{
  QUrl url;
  QByteArray sha256;
  qint64 size;
};

struct Release
{
  Build build;
  Asset asset;
};

QUrl manifestUrl();
std::optional<Release> parseManifest(const QByteArray &json, Platform platform);

class Machine
{
public:
  Machine(Build current, Platform platform);
  bool check(bool manual);
  void checked(const QByteArray &json);
  bool download();
  bool receive(qint64 bytes);
  bool install();
  bool restart();
  void fail(const QString &reason);

  Phase phase() const
  {
    return m_phase;
  }
  const std::optional<Release> &release() const
  {
    return m_release;
  }
  const QString &error() const
  {
    return m_error;
  }
  int percent() const;

private:
  Build m_current;
  Platform m_platform;
  Phase m_phase = Phase::Idle;
  std::optional<Release> m_release;
  qint64 m_received = 0;
  QString m_error;
};

} // namespace deskflow::gui::update
