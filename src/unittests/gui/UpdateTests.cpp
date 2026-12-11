/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "gui/update/Update.h"

#include <QTest>

using namespace deskflow::gui::update;

class UpdateTests : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void selectsOnlySupportedAssets();
  void malformedManifestFails();
  void comparisonRejectsSameOrOlder();
  void devBuildRequiresManualCheck();
  void enforcesInstallOrder();
};

namespace {
const QByteArray manifest = R"({
  "commit":"0123456789abcdef0123456789abcdef01234567", "build":8, "attempt":1, "published":"2026-12-11T09:00:00Z",
  "assets":{
    "windows-x64":{"url":"https://github.com/TOX9C/seamline/releases/download/continuous/seamline-8.1-windows-x64.msi",
      "sha256":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "size":40},
    "macos-arm64":{"url":"https://github.com/TOX9C/seamline/releases/download/continuous/seamline-8.1-macos-arm64.dmg",
      "sha256":"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb", "size":60}
  }
})";
const Build current{"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 7};
} // namespace

void UpdateTests::selectsOnlySupportedAssets()
{
  const auto windows = parseManifest(manifest, Platform::WindowsX64);
  const auto mac = parseManifest(manifest, Platform::MacArm64);
  QVERIFY(windows && mac);
  QCOMPARE(windows->asset.size, 40);
  QCOMPARE(mac->asset.size, 60);
  QCOMPARE(windows->asset.sha256, QByteArray(32, '\xaa'));
  QVERIFY(mac->asset.url.path().endsWith("-macos-arm64.dmg"));
  QVERIFY(!parseManifest(manifest, Platform::Unsupported));
}

void UpdateTests::malformedManifestFails()
{
  QList<QByteArray> bad{
      "{",
      "{}",
      QByteArray(manifest).replace("\"build\":8", "\"build\":8.5"),
      QByteArray(manifest).replace("\"size\":40", "\"size\":0"),
      QByteArray(manifest).replace("windows-x64", "windows-arm64"),
      QByteArray(manifest).replace("github.com", "offsite.example"),
      QByteArray(manifest).replace("8.1-windows", "9.1-windows"),
      QByteArray(manifest).replace("aaaaaaaa", "notahash")
  };
  for (const auto &json : bad) {
    Machine updater(current, Platform::WindowsX64);
    QVERIFY(updater.check(false));
    updater.checked(json);
    QCOMPARE(updater.phase(), Phase::Failed);
  }
}

void UpdateTests::comparisonRejectsSameOrOlder()
{
  for (const Build &build :
       {Build{"0123456789abcdef0123456789abcdef01234567", 7}, Build{current.commit, 8}, Build{current.commit, 9}}) {
    Machine updater(build, Platform::MacArm64);
    QVERIFY(updater.check(false));
    updater.checked(manifest);
    QCOMPARE(updater.phase(), Phase::UpToDate);
  }
  Machine updater(current, Platform::MacArm64);
  QVERIFY(updater.check(false));
  updater.checked(manifest);
  QCOMPARE(updater.phase(), Phase::Available);
}

void UpdateTests::devBuildRequiresManualCheck()
{
  Machine updater({"dev", 0}, Platform::MacArm64);
  QVERIFY(!updater.check(false));
  QCOMPARE(updater.phase(), Phase::Idle);
  QVERIFY(updater.check(true));
  updater.checked(manifest);
  QCOMPARE(updater.phase(), Phase::Available);
}

void UpdateTests::enforcesInstallOrder()
{
  Machine updater(current, Platform::WindowsX64);
  QVERIFY(!updater.download());
  QVERIFY(!updater.install());
  QVERIFY(updater.check(true));
  QVERIFY(!updater.check(true));
  QCOMPARE(updater.phase(), Phase::Checking);
  updater.checked(manifest);
  QVERIFY(updater.download());
  QCOMPARE(updater.phase(), Phase::Downloading);
  QVERIFY(!updater.check(true));
  QVERIFY(!updater.install());
  QVERIFY(updater.receive(20));
  QCOMPARE(updater.percent(), 50);
  QVERIFY(!updater.receive(21));
  QCOMPARE(updater.phase(), Phase::Failed);

  QVERIFY(updater.check(true));
  updater.checked(manifest);
  QVERIFY(updater.download());
  QVERIFY(updater.receive(40));
  QVERIFY(updater.install());
  QCOMPARE(updater.phase(), Phase::Installing);
  QVERIFY(updater.restart());
  QCOMPARE(updater.phase(), Phase::Restarting);
  QVERIFY(!updater.check(true));
}

QTEST_GUILESS_MAIN(UpdateTests)
#include "UpdateTests.moc"
