/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "common/Constants.h"
#include "gui/StyleUtils.h"
#include "gui/Theme.h"
#include "gui/config/ServerConfig.h"
#include "gui/dialogs/QuickDialogs.h"
#include "gui/dialogs/SettingsDialog.h"
#include "gui/update/Updater.h"
#include "gui/widgets/QuickPanel.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QOperatingSystemVersion>
#include <QPushButton>
#include <QSignalSpy>
#include <QSlider>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>

using namespace deskflow::gui;
using namespace deskflow::core;

class QuickPanelTests : public QObject
{
  Q_OBJECT
  QTemporaryDir m_dir;

  static void
  checkSummary(const QLabel *label, const QString &expected, Qt::TextElideMode mode, const QString &toolTip = {})
  {
    QVERIFY(label);
    QCOMPARE(label->toolTip(), toolTip.isEmpty() ? expected : toolTip);
    QCOMPARE(label->text(), label->fontMetrics().elidedText(expected, mode, 200));
  }

private Q_SLOTS:
  void initTestCase()
  {
    QVERIFY(m_dir.isValid());
    qputenv("XDG_CONFIG_HOME", m_dir.path().toUtf8());
    qputenv("XDG_STATE_HOME", m_dir.path().toUtf8());
    Settings::setValue(Settings::Core::ComputerName, "Windows-PC");
    Settings::setValue(Settings::Client::RemoteHost, "Office.local");
  }
  void rolesAndActions()
  {
    ServerConfig config;
    config.addClient("MacBook Air");
    QVERIFY(config.splitPeerDisplays(false));
    QuickPanel panel;
    panel.refresh(
        config, Settings::CoreMode::Server, ProcessState::Started, ConnectionState::Connected, {"MacBook Air"}, {}, true
    );
    panel.setUpdate(update::Machine({{}, 9}, update::Platform::MacArm64));
    panel.show();
    QCoreApplication::processEvents();
    auto *status = panel.findChild<QLabel *>("status");
    checkSummary(status, "Connected to MacBook Air", Qt::ElideRight);
    auto *toggle = panel.findChild<QPushButton *>("toggle");
    QVERIFY(toggle);
    QSignalSpy spy(&panel, &QuickPanel::toggleSharing);
    toggle->click();
    QCOMPARE(spy.count(), 1);
    QSignalSpy copySpy(&panel, &QuickPanel::clipboardChanged);
    auto *clipboard = panel.findChild<QPushButton *>("clipboard");
    QVERIFY(clipboard);
    QVERIFY(clipboard->isVisible());
    auto *layout = panel.findChild<QPushButton *>("displayLayout");
    QVERIFY(layout);
    QVERIFY(layout->isVisible());
    clipboard->click();
    QCOMPARE(copySpy.count(), 1);
    panel.refresh(config, Settings::CoreMode::Client, ProcessState::Started, ConnectionState::Connected, {}, {}, true);
    QVERIFY(clipboard->isHidden());
    QVERIFY(layout->isHidden());
    auto *connection = panel.findChild<QWidget *>("connection");
    QVERIFY(connection);
    QCOMPARE(connection->accessibleName(), "Receiving from Office.local");
    auto *detail = panel.findChild<QLabel *>("detail");
    checkSummary(status, "Connected to Office.local", Qt::ElideRight);
    checkSummary(detail, "Cross the screen edge to switch", Qt::ElideMiddle, "Receiving from Office.local");
    // the tools sit in one bar along the bottom, in a fixed order
    QStringList tools;
    for (const auto *tool : panel.findChild<QWidget *>("toolbar")->findChildren<QToolButton *>())
      if (tool->isVisibleTo(&panel))
        tools << tool->accessibleName();
    QStringList expected{"Connection", "Security", "Software update", "Logs", "Preferences"};
    if (!update::Updater::supported())
      expected.removeOne("Software update");
    QCOMPARE(tools, expected);
    panel.adjustSize();
    panel.refresh(
        config, Settings::CoreMode::Client, ProcessState::Stopped, ConnectionState::Disconnected, {}, {}, false
    );
    checkSummary(status, "Paused", Qt::ElideRight);
    checkSummary(detail, "Nothing is shared right now", Qt::ElideMiddle);
    panel.refresh(
        config, Settings::CoreMode::None, ProcessState::Stopped, ConnectionState::Disconnected, {}, {}, false
    );
    QCOMPARE(toggle->text(), "Set up");
  }

  void audioControls()
  {
    ServerConfig config;
    QuickPanel panel;
    auto findButton = [&panel](const QString &label) -> QPushButton * {
      for (auto *button : panel.findChildren<QPushButton *>())
        if (button->accessibleName() == label)
          return button;
      return nullptr;
    };
    auto *send = findButton("Send system audio");
    auto *play = findButton("Play client audio");
    QVERIFY(send && play);
    QSignalSpy changed(&panel, &QuickPanel::audioChanged);
    using Mode = Settings::CoreMode;
    auto refresh = [&](Mode mode, const QString &state = {}) {
      panel.refresh(config, mode, ProcessState::Started, ConnectionState::Connected, {}, {}, true, state);
    };
    refresh(Mode::None);
    QVERIFY(send->isHidden() && play->isHidden());
    refresh(Mode::Server);
    QVERIFY(send->isHidden());
    QVERIFY(!play->isChecked());
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    QVERIFY(!play->isHidden());
    QVERIFY(play->isEnabled());
    play->click();
    QCOMPARE(changed.takeFirst().first().toBool(), true);
    Settings::setValue(Settings::Security::CheckPeers, false);
    refresh(Mode::Server);
    QVERIFY(!play->isEnabled());
    Settings::setValue(Settings::Security::CheckPeers, true);
#else
    QVERIFY(play->isHidden());
#endif
    refresh(Mode::Client);
    QVERIFY(play->isHidden());
    QVERIFY(!send->isChecked());
#ifdef Q_OS_MACOS
    QVERIFY(!send->isHidden());
    if (QOperatingSystemVersion::current() < QOperatingSystemVersion(QOperatingSystemVersion::MacOS, 14, 2)) {
      QVERIFY(!send->isEnabled());
      return;
    }
    QVERIFY(send->isEnabled());
    send->click();
    QCOMPARE(changed.takeFirst().first().toBool(), true);
    Settings::setValue(Settings::Client::AudioTarget, Settings::audioTarget());
    refresh(Mode::Client, "streaming");
    QVERIFY(send->isChecked());
    QCOMPARE(send->accessibleDescription(), "Streaming");
    QVERIFY(send->toolTip().contains("only on the main computer"));
    refresh(Mode::Client, "captureFailed");
    QCOMPARE(send->accessibleDescription(), "Check audio permissions");
    Settings::setValue(Settings::Client::RemoteHost, "Other.local");
    refresh(Mode::Client);
    QVERIFY(!send->isChecked());
    Settings::setValue(Settings::Client::RemoteHost, "Office.local,Other.local");
    refresh(Mode::Client);
    QVERIFY(!send->isEnabled());
    Settings::setValue(Settings::Client::RemoteHost, "Office.local");
    Settings::setValue(Settings::Client::AudioTarget, QString());
    Settings::setValue(Settings::Security::TlsEnabled, false);
    refresh(Mode::Client);
    QVERIFY(!send->isEnabled());
    Settings::setValue(Settings::Security::TlsEnabled, true);
#else
    QVERIFY(send->isHidden());
#endif
  }

  void microphoneControls()
  {
    ServerConfig config;
    QuickPanel panel;
    auto *toggle = panel.findChild<QPushButton *>("microphone");
    auto *device = panel.findChild<QComboBox *>("microphoneDevice");
    QVERIFY(toggle && device);
    using Mode = Settings::CoreMode;
    auto refresh = [&](Mode mode) {
      panel.refresh(
          config, mode, ProcessState::Started, ConnectionState::Connected, {"Mac"}, {}, true, {}, "streaming"
      );
    };
    refresh(Mode::None);
    QVERIFY(toggle->isHidden() && device->isHidden());
    refresh(Mode::Server);
    QVERIFY(device->isHidden());
#ifdef Q_OS_WIN
    QVERIFY(!toggle->isHidden() && !toggle->isChecked());
    Settings::setValue(Settings::Security::CheckPeers, false);
    refresh(Mode::Server);
    QVERIFY(!toggle->isEnabled());
    Settings::setValue(Settings::Security::CheckPeers, true);
#else
    QVERIFY(toggle->isHidden());
#endif
    refresh(Mode::Client);
#ifdef Q_OS_MACOS
    QVERIFY(!toggle->isHidden() && !toggle->isChecked() && !device->isHidden());
    Settings::setValue(Settings::Client::MicrophoneDevice, "test-missing-device");
    Settings::setValue(Settings::Client::MicrophoneTarget, Settings::audioTarget());
    refresh(Mode::Client);
    QVERIFY(toggle->isChecked() && toggle->isEnabled());
    QVERIFY(!device->currentData().isValid());
    QSignalSpy changed(device, &QComboBox::currentIndexChanged);
    refresh(Mode::Client);
    QCOMPARE(changed.count(), 0);
    QVERIFY(!toggle->toolTip().contains("restart"));
    Settings::setValue(Settings::Client::RemoteHost, "Other.local");
    refresh(Mode::Client);
    QVERIFY(!toggle->isChecked() && !toggle->isEnabled());
    Settings::setValue(Settings::Client::RemoteHost, "Office.local");
    Settings::setValue(Settings::Client::MicrophoneTarget);
    Settings::setValue(Settings::Client::MicrophoneDevice);
#else
    QVERIFY(toggle->isHidden() && device->isHidden());
#endif
  }

  void audioLevels()
  {
    ServerConfig config;
    QuickPanel panel;
    QSignalSpy changes(&panel, &QuickPanel::audioChanged);
    auto *volume = panel.findChild<QSlider *>("streamVolume");
    auto *mixer = panel.findChild<QPushButton *>("appMixer");
    QVERIFY(volume && mixer);
    using Mode = Settings::CoreMode;
    auto refresh = [&](Mode mode) {
      panel.refresh(config, mode, ProcessState::Started, ConnectionState::Connected, {}, {}, true, "streaming");
    };
    refresh(Mode::Server);
    QVERIFY(!volume->isVisibleTo(&panel));
    Settings::setValue(Settings::Server::PlayAudio, true);
    refresh(Mode::Server);
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    QVERIFY(volume->isVisibleTo(&panel));
    QVERIFY(!mixer->isVisibleTo(&panel));
    QCOMPARE(volume->value(), 100);
    volume->setValue(32);
    QCOMPARE(Settings::value(Settings::Server::AudioVolume).toInt(), 32);
    Settings::setValue(Settings::Server::AudioVolume, 40);
    refresh(Mode::Server);
    QCOMPARE(volume->value(), 40);
#endif
    Settings::setValue(Settings::Client::AudioTarget, Settings::audioTarget());
    refresh(Mode::Client);
#ifdef Q_OS_MACOS
    if (QOperatingSystemVersion::current() >= QOperatingSystemVersion(QOperatingSystemVersion::MacOS, 14, 2)) {
      QVERIFY(volume->isVisibleTo(&panel));
      QVERIFY(mixer->isVisibleTo(&panel));
      QCOMPARE(volume->value(), 100);
      volume->setValue(0);
      QCOMPARE(Settings::value(Settings::Client::AudioVolume).toInt(), 0);
      refresh(Mode::Server);
      QCOMPARE(volume->value(), 40);
      refresh(Mode::Client);
      QCOMPARE(volume->value(), 0);
    }
#else
    QVERIFY(!volume->isVisibleTo(&panel));
#endif
    QCOMPARE(changes.count(), 0);
    Settings::setValue(Settings::Server::PlayAudio);
    Settings::setValue(Settings::Server::AudioVolume);
    Settings::setValue(Settings::Client::AudioVolume);
    Settings::setValue(Settings::Client::AudioTarget);
  }

  void contentHeight()
  {
    ServerConfig config;
    QuickPanel panel;
    panel.show();
    const auto refresh = [&](Settings::CoreMode mode) {
      panel.refresh(config, mode, ProcessState::Started, ConnectionState::Connected, {}, {}, true);
      QCoreApplication::processEvents();
      return panel.sizeHint().height();
    };
    const int few = refresh(Settings::CoreMode::None);
    QSignalSpy changed(&panel, &QuickPanel::contentHeightChanged);
    QVERIFY(refresh(Settings::CoreMode::Server) > few);
    QVERIFY(changed.count() > 0);
    QCOMPARE(refresh(Settings::CoreMode::None), few);
  }

  void appearance()
  {
    const auto original = Settings::value(Settings::Gui::Appearance);
    Settings::setValue(Settings::Gui::Appearance, "system");
    auto choose = [](const QString &mode, bool save) {
      QTimer::singleShot(0, [mode, save] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        auto *choice = dialog->findChild<QComboBox *>();
        const auto index = choice ? choice->findData(mode) : -1;
        if (index < 0) {
          dialog->reject();
          QFAIL("Appearance option unavailable");
        }
        choice->setCurrentIndex(index);
        dialog->done(save ? QDialog::Accepted : QDialog::Rejected);
      });
      QCOMPARE(showPreferences(nullptr), PreferencesResult::Close);
    };
    choose("dark", false);
    QCOMPARE(Settings::value(Settings::Gui::Appearance).toString(), "system");
    choose("dark", true);
    QCOMPARE(Settings::value(Settings::Gui::Appearance).toString(), "dark");
    QuickPanel panel;
    const auto dark = panel.styleSheet();
    choose("light", true);
    panel.refreshAppearance();
    QVERIFY(panel.styleSheet() != dark);
    QCOMPARE(Settings::value(Settings::Gui::Appearance).toString(), "light");
    // a token whose name begins with another's still becomes its own colour
    QVERIFY(QColor::isValidColorName(theme::css("@buttonLine")));
    QVERIFY(theme::color("@buttonLine") != theme::color("@button"));
    QCOMPARE(theme::css("border:1px solid @buttonLine;"), "border:1px solid " + theme::css("@buttonLine") + ";");
    Settings::setValue(Settings::Gui::Appearance, original);
    theme::apply();
  }

#ifdef Q_OS_MACOS
  void sharedMouse()
  {
    const auto mode = Settings::value(Settings::Core::CoreMode);
    Settings::setValue(Settings::Core::CoreMode, Settings::CoreMode::Client);
    Settings::setValue(Settings::Client::InvertYScroll, true);
    Settings::setValue(Settings::Client::XScrollScale, 0.6);
    auto change = [](int result) {
      QTimer::singleShot(0, [result] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        auto *speed = dialog->findChild<QDoubleSpinBox *>("scrollSpeed");
        auto *slider = dialog->findChild<QSlider *>();
        auto *smooth = dialog->findChild<QCheckBox *>("smoothScroll");
        auto *gestures = dialog->findChild<QCheckBox *>("mouseGestures");
        if (!speed || !slider || !smooth || !gestures) {
          dialog->reject();
          QFAIL("Missing scroll speed controls");
        }
        slider->setValue(45);
        const auto viaSlider = speed->value();
        speed->setValue(2.25);
        smooth->click();
        gestures->click();
        dialog->done(result);
        QCOMPARE(viaSlider, 4.5);
      });
      return showPreferences(nullptr);
    };
    QCOMPARE(change(QDialog::Rejected), PreferencesResult::Close);
    QCOMPARE(change(2), PreferencesResult::Advanced);
    QCOMPARE(Settings::value(Settings::Client::YScrollScale).toDouble(), 3.0);
    QVERIFY(Settings::value(Settings::Client::SmoothScroll).toBool());
    QVERIFY(!Settings::value(Settings::Client::MouseGestures).toBool());
    QCOMPARE(change(QDialog::Accepted), PreferencesResult::RestartClient);
    QCOMPARE(Settings::value(Settings::Client::YScrollScale).toDouble(), 2.25);
    QVERIFY(!Settings::value(Settings::Client::SmoothScroll).toBool());
    QVERIFY(Settings::value(Settings::Client::MouseGestures).toBool());
    QVERIFY(Settings::value(Settings::Client::InvertYScroll).toBool());
    QCOMPARE(Settings::value(Settings::Client::XScrollScale).toDouble(), 0.6);
    QTimer::singleShot(0, [] { qobject_cast<QDialog *>(QApplication::activeModalWidget())->accept(); });
    QCOMPARE(showPreferences(nullptr), PreferencesResult::Close);
    Settings::setValue(Settings::Core::CoreMode, Settings::CoreMode::Server);
    QTimer::singleShot(0, [] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      dialog->accept();
      QVERIFY(!dialog->findChild<QDoubleSpinBox *>());
    });
    QCOMPARE(showPreferences(nullptr), PreferencesResult::Close);
    Settings::setValue(Settings::Core::CoreMode, mode);
    for (const auto &key :
         {Settings::Client::MouseGestures, Settings::Client::SmoothScroll, Settings::Client::YScrollScale,
          Settings::Client::XScrollScale, Settings::Client::InvertYScroll})
      Settings::setValue(key);
  }
#endif

  void splitPreview()
  {
    ServerConfig config;
    config.addClient("MacBook-Air");
    const auto original = config;
    QTimer::singleShot(0, [] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      QVERIFY(dialog);
      dialog->reject();
    });
    QCOMPARE(chooseDisplayLayout(nullptr, config), LayoutResult::Unchanged);
    QVERIFY(config == original);
    QTimer::singleShot(0, [] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      QVERIFY(dialog);
      for (auto *button : dialog->findChildren<QPushButton *>())
        if (button->text() == "Swap sides")
          button->click();
      dialog->accept();
    });
    QCOMPARE(chooseDisplayLayout(nullptr, config), LayoutResult::Changed);
    const auto &tiles = std::as_const(config).computers();
    QCOMPARE(tiles.at(6).cellName(), "MacBook-Air#2");
    QCOMPARE(tiles.at(8).cellName(), "MacBook-Air#1");
  }

  void splitRejectsComplexLayouts()
  {
    ServerConfig config;
    config.addClient("Laptop");
    config.addClient("Tablet");
    const auto original = config;
    QVERIFY(!config.splitPeerDisplays(false));
    QVERIFY(config == original);
    QCOMPARE(chooseDisplayLayout(nullptr, config), LayoutResult::Advanced);
  }

  void splitRoundTrip()
  {
    ServerConfig config;
    config.addClient("MacBook-Air");
    QVERIFY(config.splitPeerDisplays(false));
    config.commit();
    Settings::save(false);
    const ServerConfig recalled;
    QCOMPARE(recalled.computers().at(6).cellName(), "MacBook-Air#1");
    QCOMPARE(recalled.computers().at(7).cellName(), "Windows-PC");
    QCOMPARE(recalled.computers().at(8).cellName(), "MacBook-Air#2");
    QTimer::singleShot(0, [] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      QVERIFY(dialog);
      auto *buttons = dialog->findChild<QDialogButtonBox *>();
      const bool enabled = buttons->button(QDialogButtonBox::Save)->isEnabled();
      dialog->reject();
      QVERIFY(!enabled);
    });
    QCOMPARE(chooseDisplayLayout(nullptr, config), LayoutResult::Unchanged);
  }

  void appRules()
  {
    const QStringList initial{"chrome.exe", "vlc.exe"};
    Settings::setValue(Settings::Server::GameLockNever, initial);
    QTimer::singleShot(0, [] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      QVERIFY(dialog);
      dialog->findChild<QComboBox *>()->setCurrentIndex(0);
      dialog->reject();
    });
    QVERIFY(!editGameRules(nullptr));
    QCOMPARE(Settings::value(Settings::Server::GameLockNever).toStringList(), initial);
    QTimer::singleShot(0, [] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      QVERIFY(dialog);
      dialog->findChild<QComboBox *>()->setCurrentIndex(0);
      dialog->accept();
    });
    QVERIFY(editGameRules(nullptr));
    QCOMPARE(Settings::value(Settings::Server::GameLockNever).toStringList(), QStringList{"vlc.exe"});
    QCOMPARE(Settings::value(Settings::Server::GameLockAlways).toStringList(), QStringList{"chrome.exe"});
  }

  void appRuleRemoval()
  {
    Settings::setValue(Settings::Server::GameLockNever, QStringList{"chrome.exe", "vlc.exe"});
    Settings::setValue(Settings::Server::GameLockAlways, QStringList{});
    QTimer::singleShot(0, [] {
      auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
      QVERIFY(dialog);
      for (auto *button : dialog->findChildren<QPushButton *>())
        if (button->accessibleName() == "Remove Google Chrome")
          button->click();
      dialog->accept();
    });
    QVERIFY(editGameRules(nullptr));
    QCOMPARE(Settings::value(Settings::Server::GameLockNever).toStringList(), QStringList{"vlc.exe"});
  }

  void appNames()
  {
    QCOMPARE(QuickPanel::appName("CHROME.EXE"), "Google Chrome");
    QCOMPARE(QuickPanel::appName("League of Legends.exe"), "League of Legends");
    QCOMPARE(QuickPanel::appName("game"), "game");
  }

  void trayIconsLoad()
  {
    for (const auto &mode : {QStringLiteral("dark"), QStringLiteral("light")}) {
      for (const auto &name : {QString(kRevFqdnName), QStringLiteral("%1-symbolic").arg(kRevFqdnName)}) {
        const auto path = trayIconPath(mode, name);
        QVERIFY2(!QIcon(path).pixmap(QSize(32, 32)).isNull(), qPrintable(path));
      }
    }
  }

  void cursorLock()
  {
    QuickPanel panel;
    const auto show = [&panel](const CursorLockStatus &lock) {
      panel.refresh(
          ServerConfig(), Settings::CoreMode::Server, ProcessState::Started, ConnectionState::Connected, {"Laptop"},
          lock, true
      );
    };
    const auto *status = panel.findChild<QLabel *>("status");
    const auto *detail = panel.findChild<QLabel *>("detail");
    show({true, "game: valorant.exe"});
    checkSummary(status, "Cursor locked", Qt::ElideRight);
    checkSummary(detail, "Held by valorant", Qt::ElideMiddle);
    show({});
    checkSummary(status, "Connected to Laptop", Qt::ElideRight);
  }

  void advancedPreferencesOpenUnmodified()
  {
    const ServerConfig config;
    SettingsDialog dialog(nullptr, config);
    const auto *save = dialog.findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save);
    QVERIFY(save);
    QVERIFY(!save->isEnabled());
    auto *version = dialog.findChild<QCheckBox *>("cbShowVersion");
    QVERIFY(version);
    version->toggle();
    QVERIFY(save->isEnabled());
    version->toggle();
    QVERIFY(!save->isEnabled());
  }
};

QTEST_MAIN(QuickPanelTests)
#include "QuickPanelTests.moc"
