/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SettingsTests.h"

#include <QFile>
#include <QSignalSpy>

void SettingsTests::initTestCase()
{
  QVERIFY(m_tempDir.isValid());
  qputenv("XDG_CONFIG_HOME", m_tempDir.path().toUtf8());
  qputenv("XDG_STATE_HOME", m_tempDir.path().toUtf8());
}

void SettingsTests::setSettingsFile()
{
  Settings::setSettingsFile(m_settingsFile);
}

void SettingsTests::setStateFile()
{
  Settings::setStateFile(m_stateFile);
}

void SettingsTests::settingsFile()
{
  QVERIFY(Settings::settingsFile().endsWith(m_settingsFile));
}

void SettingsTests::settingsPath()
{
  QVERIFY(Settings::settingsPath().endsWith(m_settingsPath));
}

void SettingsTests::tlsDir()
{
  QVERIFY(Settings::tlsDir().endsWith(m_expectedTlsDir));
}

void SettingsTests::tlsTrustedServersDb()
{
  QVERIFY(Settings::tlsTrustedServersDb().endsWith(m_expectedTlsServerDB));
}

void SettingsTests::tlsTrustedClientsDb()
{
  QVERIFY(Settings::tlsTrustedClientsDb().endsWith(m_expectedTlsClientDB));
}

void SettingsTests::checkValidSettings()
{
  QSignalSpy spy(Settings::instance(), &Settings::settingsChanged);
  QVERIFY(spy.isValid());

  const auto keysToCheck = QRegularExpression(QLatin1String("[^%1]").arg(Settings::Core::ComputerName));
  const auto validKeys = Settings::validKeys().filter(keysToCheck);
  for (const auto &setting : validKeys) {
    const auto value = Settings::value(setting).toString();
    QCOMPARE(Settings::defaultValue(setting).toString(), value);

    Settings::setValue(setting, "NEW_VALUE");
    QCOMPARE(spy.count(), 1);
    QCOMPARE(qvariant_cast<QString>(spy.first().at(0)), setting);
    QCOMPARE(Settings::value(setting).toString(), "NEW_VALUE");

    Settings::setValue(setting);
    QCOMPARE(spy.count(), 2);
    QCOMPARE(Settings::value(setting).toString(), value);

    // Reset the spy for the next loop
    spy.clear();
    QCOMPARE(spy.count(), 0);
  }
}

void SettingsTests::checkCleanComputerName()
{
  const auto input = QStringLiteral("--!_ _-C@o#mpu$t%e^&*(r)= +Name\n[1]2|3?4--5>6<,7`~/8*90\\.lan--..    ..");
  const auto expected = QStringLiteral("Computer_Name_1234--567890.lan");

  Settings::setValue(Settings::Core::ComputerName, input);

  QCOMPARE(Settings::value(Settings::Core::ComputerName).toString(), expected);
}

void SettingsTests::checkCleanComputerName_LongName()
{
  QString input;
  input.fill('f', 300);
  input.prepend('.');

  QString expected;
  expected.fill('f', 255);

  Settings::setValue(Settings::Core::ComputerName, input);

  QCOMPARE(Settings::value(Settings::Core::ComputerName).toString(), expected);
}

void SettingsTests::checkClearState()
{
  Settings::setValue(Settings::Gui::WindowGeometry, QRect(1, 2, 3, 4));
  QVERIFY(Settings::value(Settings::Gui::WindowGeometry).toRect().isValid());

  Settings::clearState();

  QVERIFY(!Settings::value(Settings::Gui::WindowGeometry).toRect().isValid());
}

void SettingsTests::migrateDeskflowProfile()
{
  const QTemporaryDir dir;
  QVERIFY(dir.isValid());
  const auto oldDir = dir.filePath("Deskflow");
  const auto newDir = dir.filePath("Seamline");
  QVERIFY(QDir().mkpath(oldDir + "/tls"));
  const auto oldSettings = oldDir + "/Deskflow.conf";
  const auto newSettings = newDir + "/Seamline.conf";
  const auto oldServer = oldDir + "/deskflow-server.conf";

  QSettings legacy(oldSettings, QSettings::IniFormat);
  legacy.setValue("internalConfig/screens/size", 2);
  legacy.setValue("internalConfig/screens/1/name", "mac");
  legacy.setValue("internalConfig/screens/1/display", 1);
  legacy.setValue("internalConfig/screens/2/name", "mac");
  legacy.setValue("internalConfig/screens/2/display", 2);
  legacy.setValue(Settings::Server::ExternalConfigFile, oldServer);
  legacy.setValue(Settings::Security::Certificate, oldDir + "/tls/deskflow.pem");
  legacy.setValue(Settings::Gui::AutoUpdateCheck, false);
  legacy.sync();

  const QMap<QString, QByteArray> files{
      {"deskflow-server.conf", "section: links\n mac#2:\nend\n"},
      {"tls/deskflow.pem", "existing TLS identity"},
      {"tls/trusted-servers", "existing server fingerprint"},
      {"tls/trusted-clients", "existing client fingerprint"}
  };
  for (const auto [relative, bytes] : files.asKeyValueRange()) {
    QFile file(oldDir + '/' + relative);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(bytes), bytes.size());
  }

  QVERIFY(Settings::migrateDeskflowProfile(oldSettings, newSettings, oldDir, newDir));
  QSettings migrated(newSettings, QSettings::IniFormat);
  QCOMPARE(migrated.value("internalConfig/screens/1/display").toInt(), 1);
  QCOMPARE(migrated.value("internalConfig/screens/2/display").toInt(), 2);
  QCOMPARE(migrated.value(Settings::Server::ExternalConfigFile).toString(), newDir + "/seamline-server.conf");
  QCOMPARE(migrated.value(Settings::Security::Certificate).toString(), newDir + "/tls/seamline.pem");
  // Deskflow's update check pointed at deskflow.org; Seamline's own updater starts enabled
  QVERIFY(!migrated.contains(Settings::Gui::AutoUpdateCheck));
  QCOMPARE(legacy.value(Settings::Server::ExternalConfigFile).toString(), oldServer);
  for (const auto [relative, bytes] : files.asKeyValueRange()) {
    auto migratedRelative = relative;
    migratedRelative.replace("deskflow", "seamline");
    QFile file(newDir + '/' + migratedRelative);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), bytes);
  }

  migrated.setValue("internalConfig/screens/2/display", 3);
  migrated.sync();
  QVERIFY(Settings::migrateDeskflowProfile(oldSettings, newSettings, oldDir, newDir));
  migrated.sync();
  QCOMPARE(migrated.value("internalConfig/screens/2/display").toInt(), 3);
}

QTEST_MAIN(SettingsTests)
