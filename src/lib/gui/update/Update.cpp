/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "Update.h"

#include "common/UrlConstants.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <utility>

namespace deskflow::gui::update {
namespace {
const auto releasePrefix = kUrlApp + QStringLiteral("/releases/download/continuous/");
constexpr qint64 maxAssetSize = 1024 * 1024 * 1024;
} // namespace

QUrl manifestUrl()
{
  return QUrl(releasePrefix + QStringLiteral("latest.json"));
}

std::optional<Release> parseManifest(const QByteArray &json, Platform platform)
{
  if (platform == Platform::Unsupported)
    return std::nullopt;
  const auto root = QJsonDocument::fromJson(json).object();
  const auto commit = root.value("commit").toString();
  const auto build = root.value("build").toInteger();
  const auto attempt = root.value("attempt").toInteger();
  const auto published = QDateTime::fromString(root.value("published").toString(), Qt::ISODate);
  static const QRegularExpression commitPattern(QStringLiteral("\\A[0-9a-f]{40}\\z"));
  static const QRegularExpression digestPattern(QStringLiteral("\\A[0-9a-f]{64}\\z"));
  if (build <= 0 || attempt <= 0 || !published.isValid() || !commitPattern.match(commit).hasMatch())
    return std::nullopt;

  const auto platformName = platform == Platform::WindowsX64 ? "windows-x64" : "macos-arm64";
  const auto suffix = platform == Platform::WindowsX64 ? "msi" : "dmg";
  const auto asset = root.value("assets").toObject().value(QLatin1String(platformName)).toObject();
  const auto size = asset.value("size").toInteger();
  const auto digest = asset.value("sha256").toString();
  const auto url =
      releasePrefix + QStringLiteral("seamline-%1.%2-%3.%4").arg(build).arg(attempt).arg(platformName, suffix);
  if (size <= 0 || size > maxAssetSize || asset.value("url").toString() != url ||
      !digestPattern.match(digest).hasMatch())
    return std::nullopt;
  return Release{{commit, build}, {QUrl(url), QByteArray::fromHex(digest.toLatin1()), size}};
}

Machine::Machine(Build current, Platform platform) : m_current(std::move(current)), m_platform(platform)
{
}

bool Machine::check(bool manual)
{
  if (m_platform == Platform::Unsupported || (!manual && m_current.number == 0))
    return false;
  if (m_phase != Phase::Idle && m_phase != Phase::UpToDate && m_phase != Phase::Failed && m_phase != Phase::Available)
    return false;
  m_phase = Phase::Checking;
  m_release.reset();
  m_error.clear();
  return true;
}

void Machine::checked(const QByteArray &json)
{
  if (m_phase != Phase::Checking)
    return;
  auto remote = parseManifest(json, m_platform);
  if (!remote) {
    fail(QCoreApplication::translate("Updater", "The update manifest is invalid or missing this platform."));
  } else if (remote->build.commit == m_current.commit || remote->build.number <= m_current.number) {
    m_phase = Phase::UpToDate;
  } else {
    m_release = std::move(remote);
    m_phase = Phase::Available;
  }
}

bool Machine::download()
{
  if (m_phase != Phase::Available)
    return false;
  m_received = 0;
  m_phase = Phase::Downloading;
  return true;
}

bool Machine::receive(qint64 bytes)
{
  if (m_phase != Phase::Downloading || bytes < 0)
    return false;
  if (bytes > m_release->asset.size - m_received) {
    fail(QCoreApplication::translate("Updater", "The installer is larger than expected."));
    return false;
  }
  m_received += bytes;
  return true;
}

int Machine::percent() const
{
  return m_phase == Phase::Downloading ? static_cast<int>(m_received * 100 / m_release->asset.size) : 0;
}

bool Machine::install()
{
  if (m_phase != Phase::Downloading || m_received != m_release->asset.size)
    return false;
  m_phase = Phase::Installing;
  return true;
}

bool Machine::restart()
{
  if (m_phase != Phase::Installing)
    return false;
  m_phase = Phase::Restarting;
  return true;
}

void Machine::fail(const QString &reason)
{
  m_phase = Phase::Failed;
  m_release.reset();
  m_error = reason;
}

} // namespace deskflow::gui::update
