/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "Updater.h"

#include "common/Settings.h"
#include "common/VersionInfo.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>

namespace deskflow::gui::update {
namespace {
constexpr auto platform =
#if defined(Q_OS_WIN) && defined(Q_PROCESSOR_X86_64)
    Platform::WindowsX64;
#elif defined(Q_OS_MACOS) && defined(Q_PROCESSOR_ARM_64)
    Platform::MacArm64;
#else
    Platform::Unsupported;
#endif

constexpr qint64 maxManifestSize = 64 * 1024;
} // namespace

Updater::Updater(QObject *parent) : QObject(parent), m_state({kUpdateCommit, kUpdateBuild}, platform)
{
}

bool Updater::supported()
{
  return platform != Platform::Unsupported;
}

QNetworkReply *Updater::get(const QUrl &url, int timeout)
{
  QNetworkRequest request(url);
  request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::UserVerifiedRedirectPolicy);
  request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::AlwaysNetwork);
  request.setMaximumRedirectsAllowed(4);
  request.setTransferTimeout(timeout);
  auto *reply = m_network.get(request);
  connect(reply, &QNetworkReply::redirected, reply, [reply](const QUrl &next) {
    const auto host = next.host();
    if (next.scheme() == QStringLiteral("https") && next.port(443) == 443 && next.userInfo().isEmpty() &&
        (host == QStringLiteral("release-assets.githubusercontent.com") ||
         host == QStringLiteral("objects.githubusercontent.com")))
      Q_EMIT reply->redirectAllowed();
    else
      reply->abort();
  });
  return reply;
}

void Updater::check(bool manual)
{
  if (!m_state.check(manual))
    return;
  Q_EMIT changed();
  auto *reply = get(manifestUrl(), 15000);
  reply->setReadBufferSize(maxManifestSize + 1);
  connect(reply, &QIODevice::readyRead, this, [this, reply] {
    if (reply->bytesAvailable() > maxManifestSize) {
      fail(tr("The update manifest is too large."));
      reply->abort();
    }
  });
  connect(reply, &QNetworkReply::finished, this, [this, reply] {
    reply->deleteLater();
    if (m_state.phase() != Phase::Checking)
      return;
    if (reply->error() != QNetworkReply::NoError) {
      fail(tr("Could not check for updates: %1").arg(reply->errorString()));
      return;
    }
    m_state.checked(reply->readAll());
    if (m_state.phase() == Phase::Failed)
      qWarning().noquote() << m_state.error();
    Q_EMIT changed();
  });
}

void Updater::download()
{
  if (!m_state.download())
    return;
  Q_EMIT changed();
  const auto &asset = m_state.release()->asset;
  m_directory = std::make_unique<QTemporaryDir>(QDir::tempPath() + "/seamline-update-XXXXXX");
  m_file.setFileName(m_directory->filePath(platform == Platform::WindowsX64 ? "update.msi" : "update.dmg"));
  if (!m_directory->isValid() || !m_file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
    fail(tr("Could not create a temporary file for the update."));
    return;
  }

  m_hash.reset();
  auto *reply = get(asset.url, 60000);
  reply->setReadBufferSize(256 * 1024);
  const auto read = [this, reply] {
    if (m_state.phase() != Phase::Downloading)
      return;
    const auto bytes = reply->readAll();
    if (bytes.isEmpty())
      return;
    if (!m_state.receive(bytes.size())) {
      fail(m_state.error());
      reply->abort();
      return;
    }
    if (m_file.write(bytes) != bytes.size()) {
      fail(tr("Could not write the temporary installer."));
      reply->abort();
      return;
    }
    m_hash.addData(bytes);
    Q_EMIT changed();
  };
  connect(reply, &QIODevice::readyRead, this, read);
  connect(reply, &QNetworkReply::finished, this, [this, reply, read] {
    reply->deleteLater();
    if (m_state.phase() != Phase::Downloading)
      return;
    if (reply->error() != QNetworkReply::NoError) {
      fail(tr("Could not download the update: %1").arg(reply->errorString()));
      return;
    }
    read();
    if (m_state.phase() != Phase::Downloading)
      return;
    if (!m_file.flush() || m_file.size() != m_state.release()->asset.size ||
        m_hash.result() != m_state.release()->asset.sha256) {
      fail(tr("The downloaded installer did not pass verification."));
      return;
    }
    m_file.close();
    install();
  });
}

void Updater::fail(const QString &reason)
{
  m_state.fail(reason);
  m_file.close();
  m_directory.reset();
  qWarning().noquote() << m_state.error();
  Q_EMIT changed();
}

void Updater::install()
{
  if (!m_state.install())
    return;
  Q_EMIT changed();
  auto env = QProcessEnvironment::systemEnvironment();
  env.insert("SEAMLINE_UPDATE_PID", QString::number(QCoreApplication::applicationPid()));
  env.insert("SEAMLINE_UPDATE_FILE", QDir::toNativeSeparators(m_file.fileName()));
  env.insert("SEAMLINE_UPDATE_EXE", QDir::toNativeSeparators(QCoreApplication::applicationFilePath()));
  env.insert("SEAMLINE_UPDATE_SHA256", QString::fromLatin1(m_state.release()->asset.sha256.toHex()));
  QProcess helper;
#if defined(Q_OS_MACOS)
  const QString destination = QStringLiteral("/Applications/Seamline.app");
  const QFileInfo existing(destination);
  if (!QFileInfo("/Applications").isWritable() || (existing.exists() && !existing.isWritable())) {
    fail(tr("Seamline cannot write to /Applications/Seamline.app. Ask an administrator to give you permission."));
    return;
  }
  QFile script(QStringLiteral(":/update/install-macos.sh"));
  if (!script.open(QIODevice::ReadOnly)) {
    fail(tr("The macOS update helper is missing."));
    return;
  }
  helper.setProgram(QStringLiteral("/bin/sh"));
  helper.setWorkingDirectory(m_directory->path());
  helper.setArguments({QStringLiteral("-c"), QString::fromUtf8(script.readAll())});
#elif defined(Q_OS_WIN)
  if (Settings::isPortableMode()) {
    fail(tr("This portable copy cannot be updated in place. Install Seamline with the Windows MSI first."));
    return;
  }
  QFile script(QStringLiteral(":/update/install-windows.ps1"));
  if (!script.open(QIODevice::ReadOnly)) {
    fail(tr("The Windows update helper is missing."));
    return;
  }
  const auto command = QString::fromUtf8(script.readAll());
  const QByteArray encoded(reinterpret_cast<const char *>(command.utf16()), command.size() * sizeof(char16_t));
  helper.setProgram(qEnvironmentVariable("SystemRoot") + "/System32/WindowsPowerShell/v1.0/powershell.exe");
  // Windows keeps the process working directory open, preventing update cleanup.
  helper.setWorkingDirectory(qEnvironmentVariable("SystemRoot") + "/System32");
  helper.setArguments(
      {"-NoProfile", "-NonInteractive", "-WindowStyle", "Hidden", "-EncodedCommand",
       QString::fromLatin1(encoded.toBase64())}
  );
#endif
  helper.setProcessEnvironment(env);
  if (!helper.startDetached()) {
    fail(tr("Could not start the Seamline update helper."));
    return;
  }
  m_directory->setAutoRemove(false);
  if (m_state.restart()) {
    Q_EMIT changed();
    Q_EMIT quitToInstall();
  }
}

} // namespace deskflow::gui::update
