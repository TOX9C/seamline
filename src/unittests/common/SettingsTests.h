/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "common/Settings.h"

#include <QTemporaryDir>
#include <QTest>

class SettingsTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  // Test are run in order top to bottom
  void setSettingsFile();
  void setStateFile();
  void settingsFile();
  void settingsPath();
  void tlsDir();
  void tlsTrustedServersDb();
  void tlsTrustedClientsDb();
  void checkValidSettings();
  void checkCleanComputerName();
  void checkCleanComputerName_LongName();
  void checkClearState();
  void migrateDeskflowProfile();

private:
  const QTemporaryDir m_tempDir;
  const QString m_settingsPath = m_tempDir.path();
  const QString m_settingsFile = m_tempDir.filePath("Seamline.conf");
  const QString m_stateFile = m_tempDir.filePath("Seamline.state");
  const QString m_expectedTlsDir = QStringLiteral("%1/tls").arg(m_settingsPath);
  const QString m_expectedTlsServerDB = QStringLiteral("%1/trusted-servers").arg(m_expectedTlsDir);
  const QString m_expectedTlsClientDB = QStringLiteral("%1/trusted-clients").arg(m_expectedTlsDir);
};
