/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "MainWindow.h"
#include "ui_MainWindow.h"

#include "Diagnostic.h"
#include "StyleUtils.h"
#include "Theme.h"

#include "dialogs/AboutDialog.h"
#include "dialogs/ClientConfigDialog.h"
#include "dialogs/FingerprintDialog.h"
#include "dialogs/HelpDialog.h"
#include "dialogs/ServerConfigDialog.h"
#include "dialogs/SettingsDialog.h"

#include "common/PlatformInfo.h"
#include "common/Settings.h"
#include "common/UrlConstants.h"
#include "common/VersionInfo.h"
#include "dialogs/QuickDialogs.h"
#include "gui/Messages.h"
#include "gui/TlsUtility.h"
#include "gui/core/CoreProcess.h"
#include "gui/ipc/DaemonIpcClient.h"
#include "gui/widgets/LogDock.h"
#include "net/FingerprintDatabase.h"
#include "widgets/QuickPanel.h"

#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkInterface>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScreen>
#include <QScrollBar>
#include <QSignalBlocker>

#include <memory>

#if defined(Q_OS_MACOS)
#include "common/MacMicrophones.h"
#include <ApplicationServices/ApplicationServices.h>
#include <QPointer>
#endif

using namespace deskflow::gui;

namespace {

//! \p base with a padlock in its lower right corner, the tray icon while the cursor is locked
QIcon withLockBadge(const QIcon &base)
{
  QPixmap pixmap = base.pixmap(QSize(64, 64));
  if (pixmap.isNull()) {
    return base;
  }

  const QSizeF size = pixmap.deviceIndependentSize();
  const QRectF body(size.width() * 0.48, size.height() * 0.6, size.width() * 0.48, size.height() * 0.38);
  const QRectF shackle(
      body.left() + body.width() * 0.22, body.top() - body.height() * 0.55, body.width() * 0.56, body.height() * 1.1
  );
  const qreal stroke = size.width() * 0.08;

  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);

  // clear a margin so the padlock reads apart from the logo, also in a mask icon
  painter.setCompositionMode(QPainter::CompositionMode_Clear);
  painter.setPen(QPen(Qt::black, stroke * 2.5));
  painter.drawArc(shackle, 0, 180 * 16);
  painter.setBrush(Qt::black);
  painter.drawRoundedRect(body.adjusted(-stroke, -stroke, stroke, stroke), stroke, stroke);

  painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
  painter.setPen(QPen(QColor(0xf0, 0xa0, 0x20), stroke));
  painter.setBrush(Qt::NoBrush);
  painter.drawArc(shackle, 0, 180 * 16);
  painter.setPen(Qt::NoPen);
  painter.setBrush(QColor(0xf0, 0xa0, 0x20));
  painter.drawRoundedRect(body, stroke * 0.6, stroke * 0.6);
  painter.end();

  QIcon icon(pixmap);
  icon.setIsMask(base.isMask());
  return icon;
}

} // namespace

MainWindow::MainWindow()
    : ui{std::make_unique<Ui::MainWindow>()},
      m_coreProcess(m_serverConfig),
      m_trayIcon{new QSystemTrayIcon(this)},
      m_guiDupeChecker{new QLocalServer(this)},
      m_daemonIpcClient{new ipc::DaemonIpcClient(this)},
      m_logDock{new LogDock(this)},
      m_menuFile{new QMenu(this)},
      m_menuEdit{new QMenu(this)},
      m_menuView{new QMenu(this)},
      m_menuHelp{new QMenu(this)},
      m_actionAbout{new QAction(this)},
      m_actionMinimize{new QAction(this)},
      m_actionQuit{new QAction(this)},
      m_actionTrayQuit{new QAction(this)},
      m_actionRestore{new QAction(this)},
      m_actionSettings{new QAction(this)},
      m_actionStartCore{new QAction(this)},
      m_actionRestartCore{new QAction(this)},
      m_actionStopCore{new QAction(this)},
      m_actionShowHelp{new QAction(this)},
      m_networkMonitor{new NetworkMonitor(this)}
{
  m_setup = new QDialog(this);
  ui->setupUi(m_setup);

  m_panel = new QuickPanel(this);
  setCentralWidget(m_panel);

  setWindowIcon(QIcon::fromTheme(kRevFqdnName));

  addDockWidget(Qt::BottomDockWidgetArea, m_logDock);

  // Setup Actions
  m_actionAbout->setMenuRole(QAction::AboutRole);
  m_actionAbout->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::HelpAbout));

  m_actionMinimize->setIcon(QIcon::fromTheme(QStringLiteral("window-minimize-pip")));
  m_actionRestore->setIcon(QIcon::fromTheme(QStringLiteral("window-restore-pip")));

  if (!deskflow::platform::isWindows()) {
    m_actionQuit->setShortcut(QKeySequence::Quit);
    m_actionTrayQuit->setShortcut(QKeySequence::Quit);
  }

  m_actionQuit->setIcon(QIcon::fromTheme("application-exit"));
  m_actionQuit->setMenuRole(QAction::QuitRole);

  m_actionTrayQuit->setIcon(QIcon::fromTheme("application-exit"));
  m_actionTrayQuit->setMenuRole(QAction::NoRole);

  m_actionSettings->setIcon(QIcon::fromTheme(QStringLiteral("configure")));
  m_actionSettings->setMenuRole(QAction::PreferencesRole);
  m_actionSettings->setShortcut(QKeySequence::Preferences);

  m_actionStartCore->setIcon(QIcon::fromTheme(QStringLiteral("system-run")));
  m_actionStartCore->setMenuRole(QAction::NoRole);

  m_actionRestartCore->setVisible(false);
  m_actionRestartCore->setIcon(QIcon::fromTheme(QStringLiteral("view-refresh")));
  m_actionRestartCore->setMenuRole(QAction::NoRole);

  m_actionStopCore->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::ProcessStop));
  m_actionStopCore->setMenuRole(QAction::NoRole);

  m_actionShowHelp->setIcon(QIcon::fromTheme(QStringLiteral("question")));
  m_actionShowHelp->setMenuRole(QAction::NoRole);
  m_actionShowHelp->setShortcut(QKeySequence::HelpContents);

  // Setup the Instance Checking
  // In case of a previous crash remove first
  QLocalServer::removeServer(m_guiSocketName);
  m_guiDupeChecker->listen(m_guiSocketName);

  createMenuBar();
  setupControls();
  updateText();
  connectSlots();
  setupPanel();
  setupTrayIcon();
  updateComputerName();
  setHelpFilePath();

  qDebug().noquote() << "active settings path:" << Settings::settingsPath();

  // Force generation of a certificate on the host
  if (TlsUtility::isEnabled()) {
    if (Settings::value(Settings::Security::KeySize).toInt() < 2048) {
      QMessageBox::information(
          this, kAppName,
          tr("The encryption key of this computer is too short. %1 will create a new 2048-bit key.").arg(kAppName)
      );
      Settings::setValue(Settings::Security::KeySize, 2048);
    }
    if (!TlsUtility::isCertValid()) {
      generateCertificate();
    } else {
      m_fingerprint = {QCryptographicHash::Sha256, TlsUtility::certFingerprint()};
    }
  }

  applyConfig();
  restoreWindow();

#ifdef Q_OS_MACOS
  // Route native quits (Cmd+Q / Apple menu Quit / Dock "Quit") to the usual close-to-tray decision instead.
  installQuitHandler([this] { return !maybeHideToTray(); });
#endif
}
MainWindow::~MainWindow()
{
  // Stop network monitoring
  if (m_networkMonitor) {
    m_networkMonitor->stopMonitoring();
  }

  m_guiDupeChecker->close();
  m_coreProcess.cleanup();
}

void MainWindow::restoreWindow()
{
  const auto saved = Settings::value(Settings::Gui::WindowGeometry).toRect();
  adjustSize();
  if (saved.isValid())
    move(saved.topLeft());
  if (!saved.isValid() || !QGuiApplication::screenAt(frameGeometry().center())) {
    move(QGuiApplication::primaryScreen()->availableGeometry().center() - rect().center());
  }
}

void MainWindow::setupControls()
{
  secureSocket(false);

  if (Settings::value(Settings::Core::LastVersion).toString() != kVersion) {
    Settings::setValue(Settings::Core::LastVersion, kVersion);
  }

  // Logs are a session-only diagnostic view. Older versions opened them by default.
  m_logDock->hide();
  for (auto *button : m_setup->findChildren<QPushButton *>())
    button->setAutoDefault(false);
  ui->setupLayout->addStrut(400);
  // the box puts the two in the order each platform expects
  auto *buttons = new QDialogButtonBox(m_setup);
  buttons->addButton(ui->btnCancel, QDialogButtonBox::RejectRole);
  buttons->addButton(ui->btnApply, QDialogButtonBox::AcceptRole);
  ui->setupLayout->addWidget(buttons);
  ui->btnApply->setDefault(true);
  ui->cbHostname->lineEdit()->setPlaceholderText(tr("Hostname or IP address"));

  ui->lineEditName->setValidator(new QRegularExpressionValidator(m_nameRegEx, this));
}

//////////////////////////////////////////////////////////////////////////////
// Begin slots
//////////////////////////////////////////////////////////////////////////////

// remember: using queued connection allows the render loop to run before
// executing the slot. the default is to instantly call the slot when the
// signal is emitted from the thread that owns the receiver's object.
void MainWindow::connectSlots()
{
  connect(Settings::instance(), &Settings::serverSettingsChanged, this, &MainWindow::serverConfigSaving);
  connect(Settings::instance(), &Settings::settingsChanged, this, &MainWindow::settingsChanged);

  connect(&m_coreProcess, &CoreProcess::error, this, &MainWindow::coreProcessError);
  connect(&m_coreProcess, &CoreProcess::logLine, this, &MainWindow::handleLogLine);
  connect(&m_coreProcess, &CoreProcess::cursorLockRecovered, this, &MainWindow::setCursorLock);
  connect(
      &m_coreProcess, &CoreProcess::processStateChanged, this, &MainWindow::coreProcessStateChanged,
      Qt::QueuedConnection
  );
  connect(&m_coreProcess, &CoreProcess::connectionStateChanged, this, &MainWindow::coreConnectionStateChanged);
  connect(&m_coreProcess, &CoreProcess::secureSocket, this, &MainWindow::secureSocket);
  connect(
      &m_coreProcess, &CoreProcess::daemonIpcClientConnectionFailed, this, &MainWindow::daemonIpcClientConnectionFailed
  );

  connect(m_actionAbout, &QAction::triggered, this, &MainWindow::openAboutDialog);
  connect(m_actionMinimize, &QAction::triggered, this, &MainWindow::hide);

  connect(m_actionQuit, &QAction::triggered, this, &MainWindow::close);
  connect(m_actionTrayQuit, &QAction::triggered, this, &MainWindow::close);
  connect(m_actionRestore, &QAction::triggered, this, &MainWindow::showAndActivate);
  connect(m_actionSettings, &QAction::triggered, this, &MainWindow::openSettings);
  connect(m_actionStartCore, &QAction::triggered, this, &MainWindow::startCore);
  connect(m_actionRestartCore, &QAction::triggered, this, &MainWindow::resetCore);
  connect(m_actionStopCore, &QAction::triggered, this, &MainWindow::stopCore);
  connect(m_actionShowHelp, &QAction::triggered, this, &MainWindow::showHelpViewer);

  // Mac os tray will only show a menu
  if (!deskflow::platform::isMac())
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, &MainWindow::trayIconActivated);

  connect(&m_coreProcess, &CoreProcess::connectedClientsChanged, this, &MainWindow::serverClientsChanged);
  connect(&m_coreProcess, &CoreProcess::unrecognisedClient, this, &MainWindow::handleUnrecognisedClient);
  connect(&m_coreProcess, &CoreProcess::connectionRefused, this, &MainWindow::handleConnectionRefused);
  connect(&m_coreProcess, &CoreProcess::peerFingerprint, this, &MainWindow::handlePeerFingerprint);
  connect(&m_coreProcess, &CoreProcess::microphoneStateChanged, this, [this](const QString &state) {
    m_microphoneState = state;
    refreshPanel();
  });
  connect(&m_coreProcess, &CoreProcess::audioStateChanged, this, [this](const QString &state) {
    m_audioState = state;
    refreshPanel();
  });
  connect(&m_coreProcess, &CoreProcess::missingKeyboardLayouts, this, &MainWindow::handleMissingKeyboardLayouts);

  connect(ui->cbHostname, &QComboBox::editTextChanged, this, &MainWindow::refreshSetup);
  connect(ui->lineEditName, &QLineEdit::textChanged, this, &MainWindow::refreshSetup);
  connect(ui->rbModeServer, &QRadioButton::toggled, this, &MainWindow::refreshSetup);
  connect(ui->rbModeClient, &QRadioButton::toggled, this, &MainWindow::refreshSetup);
  connect(ui->btnSaveServerConfig, &QPushButton::clicked, this, &MainWindow::saveServerConfig);
  connect(ui->btnConfigureServer, &QPushButton::clicked, this, [this] { showConfigureServer(""); });
  connect(ui->btnConfigureClient, &QPushButton::clicked, this, [this] { showConfigureClient(); });
  connect(m_logDock->toggleViewAction(), &QAction::toggled, this, &MainWindow::toggleLogVisible);

  connect(m_guiDupeChecker, &QLocalServer::newConnection, this, &MainWindow::showAndActivate);

  connect(m_networkMonitor, &NetworkMonitor::ipAddressesChanged, this, &MainWindow::updateIpLabel);
}

void MainWindow::toggleLogVisible()
{
  // When the main window is hidden e.g. close to tray / minimized), this also triggers the log visibility toggle,
  // but we don't want to hide the log in this case since we would need to un-hide it when the window is shown again.
  if (!isVisible() || isMinimized()) {
    qDebug() << "not toggling log, window not visible";
    return;
  }

  QTimer::singleShot(0, this, [this] { adjustSize(); });
}

void MainWindow::settingsChanged(const QString &key)
{
  if (key == Settings::Log::Level) {
    m_coreProcess.applyLogLevel();
    return;
  }

  if (key == Settings::Core::ComputerName)
    updateComputerName();

  if ((key == Settings::Security::Certificate) || (key == Settings::Security::KeySize) ||
      (key == Settings::Security::TlsEnabled) || (key == Settings::Security::CheckPeers)) {
    if (TlsUtility::isEnabled()) {
      if (!TlsUtility::isCertValid()) {
        qWarning() << tr("invalid certificate, generating a new one");
        TlsUtility::generateCertificate();
      }
      m_fingerprint = {QCryptographicHash::Sha256, TlsUtility::certFingerprint()};
      updateFingerprintButton();
    }
    return;
  }
}

void MainWindow::serverConfigSaving()
{
  m_serverConfig.commit();
}

void MainWindow::trayIconActivated(QSystemTrayIcon::ActivationReason reason)
{
  if (reason != QSystemTrayIcon::Trigger)
    return;
  isVisible() ? hide() : showAndActivate();
}

void MainWindow::coreProcessError(CoreProcess::Error error)
{
  if (error == CoreProcess::Error::AddressMissing) {
    QMessageBox::warning(this, tr("Address missing"), tr("Enter the name or IP address of the other computer."));
  } else if (error == CoreProcess::Error::StartFailed) {
    show();
    auto message = tr("Sharing could not start.\n"
                      "Check that you have permission to run %1.")
                       .arg(kCoreBinName);

    if (Settings::value(Settings::Core::CoreMode) == Settings::CoreMode::Server) {
      const auto mode =
          Settings::value(Settings::Server::ExternalConfigFile).toBool() ? tr("read") : tr("read and write");
      message.append(
          tr("\nAlso check that you can %1 the configuration file: %2").arg(mode, Settings::serverConfigFile())
      );
    }
    QMessageBox::warning(this, kAppName, message);
  }
}

void MainWindow::startCore()
{
  // No Mode Set
  if (m_coreProcess.mode() == CoreMode::None) {
    qDebug().noquote() << "skipping core start, no mode set";
    return;
  }

  // Invalid client settings
  if (m_coreProcess.mode() == CoreMode::Client && Settings::value(Settings::Client::RemoteHost).toString().isEmpty()) {
    qDebug().noquote() << "skipping core start, undefined remotehost";
    return;
  }

  // Save current IP state when server starts
  if (m_coreProcess.mode() == CoreMode::Server && Settings::value(Settings::Core::Interface).toString().isEmpty()) {
    m_serverStartIPs = NetworkMonitor::validAddresses();
    m_serverStartSuggestedIP = m_serverStartIPs.isEmpty() ? "" : m_serverStartIPs.first();
  }

  m_actionStartCore->setVisible(false);
  m_actionRestartCore->setVisible(true);
  m_coreProcess.start();
}

void MainWindow::stopCore()
{
  qDebug() << "stopping core process";
  m_coreProcess.stop();
  m_actionStartCore->setVisible(true);
  m_actionRestartCore->setVisible(false);
}

void MainWindow::clearSettings()
{
  qDebug() << "clearing settings";

  m_networkMonitor->stopMonitoring();

  disconnect(&m_coreProcess, nullptr, this, nullptr);
  disconnect(m_guiDupeChecker, nullptr, this, nullptr);
  disconnect(m_trayIcon, nullptr, this, nullptr);
  disconnect(m_logDock->toggleViewAction(), nullptr, this, nullptr);

  m_coreProcess.stop();
  m_coreProcess.clearSettings();

  m_saveOnExit = false;
  diagnostic::clearSettings(true);
}

bool MainWindow::saveServerConfig()
{
  QString fileName = QFileDialog::getSaveFileName(this, tr("Export layout"));

  if (!fileName.isEmpty() && !m_serverConfig.save(fileName)) {
    QMessageBox::warning(this, tr("Export failed"), tr("The layout could not be written to that file."));
    return true;
  }

  return false;
}

void MainWindow::openAboutDialog()
{
  AboutDialog about(this);
  about.exec();
}

void MainWindow::openSettings()
{
  const auto result = showPreferences(this);
  m_panel->refreshAppearance();
  if (result == PreferencesResult::RestartClient && coreMode() == CoreMode::Client && m_coreProcess.isStarted())
    m_coreProcess.restart();
  if (result != PreferencesResult::Advanced)
    return;
  auto dialog = SettingsDialog(this, m_serverConfig);

  connect(&dialog, &SettingsDialog::requestRemoveAllSettings, this, &MainWindow::clearSettings, Qt::UniqueConnection);
  if (dialog.exec() == QDialog::Accepted) {
    Settings::save();
    disconnect(&dialog, &SettingsDialog::requestRemoveAllSettings, nullptr, nullptr);

    applyConfig();

    if (m_coreProcess.isStarted()) {
      m_coreProcess.restart();
    }
  }
}

void MainWindow::resetCore()
{
  m_coreProcess.restart();
}

void MainWindow::showMyFingerprint()
{
  FingerprintDialog fingerprintDialog(this, m_fingerprint);
  fingerprintDialog.exec();
}

void MainWindow::updateModeControls()
{
  const bool isServer = coreMode() == CoreMode::Server;
  toggleCanRunCore(canRunCore());
  if (isServer) {
    m_networkMonitor->startMonitoring();
  } else {
    m_networkMonitor->stopMonitoring();
  }

  updateModeControlLabels();
  refreshPanel();
}

void MainWindow::updateModeControlLabels()
{
  const bool isServer = m_coreProcess.mode() == CoreMode::Server;
  QString startText;
  QString stopText;
  QIcon startIcon;
  QIcon stopIcon;

  if (isServer) {
    startText = tr("Start");
    stopText = tr("Pause");
    startIcon = QIcon::fromTheme(QStringLiteral("system-run"));
    stopIcon = QIcon::fromTheme(QIcon::ThemeIcon::ProcessStop);
  } else {
    startText = tr("Connect");
    stopText = tr("Pause");
    startIcon = QIcon::fromTheme(QStringLiteral("network-connect"));
    stopIcon = QIcon::fromTheme(QStringLiteral("network-disconnect"));
  }

  m_actionStartCore->setText(startText);
  m_actionStartCore->setIcon(startIcon);
  m_actionStopCore->setText(stopText);
  m_actionStopCore->setIcon(stopIcon);
}

void MainWindow::updateNetworkInfo()
{
  const auto mode = m_coreProcess.mode();
  if (mode == CoreMode::Server)
    updateIpLabel(NetworkMonitor::validAddresses());
}

void MainWindow::serverConnectionConfigureClient(const QString &clientName)
{
  m_serverConfigDialogVisible = true;
  ServerConfigDialog dialog(this, m_serverConfig);
  if (dialog.addClient(clientName) && dialog.exec() == QDialog::Accepted) {
    m_coreProcess.restart();
  }
  m_serverConfigDialogVisible = false;
  refreshPanel();
}

//////////////////////////////////////////////////////////////////////////////
// End slots
//////////////////////////////////////////////////////////////////////////////

void MainWindow::open()
{
  if (!Settings::value(Settings::Gui::Autohide).toBool())
    showAndActivate();
  else if (deskflow::platform::isMac())
    // macOS to call hide after this function ends
    QTimer::singleShot(1, this, &MainWindow::hide);
  else
    hide();

  // if a critical error was shown just before the main window (i.e. on app
  // load), it will be hidden behind the main window. therefore we need to raise
  // it up in front of the main window.
  // HACK: because the `onShown` event happens just as the window is shown, the
  // message box has a chance of being raised under the main window. to solve
  // this we delay the error dialog raise by a split second. this seems a bit
  // hacky and fragile, so maybe there's a better approach.
  const auto kCriticalDialogDelay = 100;
  QTimer::singleShot(kCriticalDialogDelay, this, &messages::raiseCriticalDialog);

  if (Settings::value(Settings::Gui::AutoUpdateCheck).toBool())
    m_updater.check(false);

  if (Settings::value(Settings::Gui::AutoStartCore).toBool()) {
    startCore();
  }
}

void MainWindow::createMenuBar()
{
  m_menuFile->addAction(m_actionStartCore);
  m_menuFile->addAction(m_actionRestartCore);
  m_menuFile->addAction(m_actionStopCore);
  m_menuFile->addSeparator();
  m_menuFile->addAction(m_actionQuit);

  m_menuEdit->addAction(m_actionSettings);

  m_menuView->addAction(m_logDock->toggleViewAction());

  m_menuHelp->addAction(m_actionShowHelp);

  if (update::Updater::supported()) {
    m_checkUpdates = m_menuHelp->addAction(tr("Check for Updates…"));
    connect(m_checkUpdates, &QAction::triggered, this, [this] { m_updater.check(true); });

    connect(&m_updater, &update::Updater::changed, this, &MainWindow::updateUpdaterControls);
    connect(&m_updater, &update::Updater::quitToInstall, this, &QWidget::close, Qt::QueuedConnection);
    updateUpdaterControls();
  }
  m_menuHelp->addSeparator();
  m_menuHelp->addAction(m_actionAbout);

  auto menuBar = new QMenuBar(this);
  menuBar->addMenu(m_menuFile);
  menuBar->addMenu(m_menuEdit);
  menuBar->addMenu(m_menuView);
  menuBar->addMenu(m_menuHelp);

  setMenuBar(menuBar);
}

void MainWindow::updateUpdaterControls()
{
  using enum update::Phase;
  const auto &state = m_updater.state();
  const auto phase = state.phase();
  const bool busy = phase == Checking || phase == Downloading || phase == Installing || phase == Restarting;
  m_checkUpdates->setEnabled(!busy);
  m_panel->setUpdate(state);
}

void MainWindow::setupTrayIcon()
{
  auto trayMenu = new QMenu(this);
  trayMenu->addActions(
      {m_actionStartCore, m_actionRestartCore, m_actionStopCore, m_actionMinimize, m_actionRestore, m_actionTrayQuit}
  );
  trayMenu->insertSeparator(m_actionMinimize);
  trayMenu->insertSeparator(m_actionTrayQuit);
  m_trayIcon->setContextMenu(trayMenu);

  setTrayIcon();
  m_trayIcon->show();
}

void MainWindow::applyConfig()
{
  if (Settings::value(Settings::Gui::ShowVersionInTitle).toBool()) {
    setWindowTitle(QStringLiteral("%1 - %2").arg(kAppName, kDisplayVersion));
  } else {
    setWindowTitle(kAppName);
  }

  const auto host = Settings::value(Settings::Client::RemoteHost).toString();
  m_coreProcess.setAddress(host);
  m_coreProcess.setMode(Settings::value(Settings::Core::CoreMode).value<CoreMode>());

  updateFingerprintButton();
  setTrayIcon();

  if (const auto ip = Settings::value(Settings::Core::Interface).toString(); !ip.isEmpty()) {
    m_serverStartIPs = {ip};
    m_serverStartSuggestedIP = ip;
  }

  updateModeControls();
}

void MainWindow::setTrayIcon()
{
  const auto setIcon = [this](const QIcon &icon) {
    m_trayIcon->setIcon(m_cursorLock.locked ? withLockBadge(icon) : icon);
  };

  QString themeIcon = kRevFqdnName;
  if (!Settings::value(Settings::Gui::SymbolicTrayIcon).toBool()) {
    if (deskflow::platform::isMac())
      setIcon(QIcon::fromTheme(themeIcon));
    else
      setIcon(QIcon(trayIconPath(QStringLiteral("dark"), themeIcon)));
    return;
  }

  themeIcon.append(QStringLiteral("-symbolic"));

  if (deskflow::platform::isWindows()) {
    QSettings settings(
        QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
        QSettings::NativeFormat
    );
    const QString theme = settings.value(QStringLiteral("SystemUsesLightTheme"), 1).toBool() ? QStringLiteral("light")
                                                                                             : QStringLiteral("dark");
    setIcon(QIcon(trayIconPath(theme, themeIcon)));
    return;
  }

  auto icon = QIcon::fromTheme(themeIcon, QIcon(trayIconPath(iconMode(), themeIcon)));
  icon.setIsMask(true);
  setIcon(icon);
}

void MainWindow::handleLogLine(const QString &line)
{
  m_logDock->appendLine(line);
  if (const auto lock = parseCursorLockLine(line); lock.has_value()) {
    setCursorLock(*lock);
  } else if (isCoreStartLine(line)) {
    setCursorLock({}); // a lock recovered from the run before no longer holds
  }
}

void MainWindow::setCursorLock(const CursorLockStatus &status)
{
  if (status == m_cursorLock) {
    return;
  }
  m_cursorLock = status;
  refreshPanel();
  const auto text = cursorLockText(Settings::value(Settings::Core::ComputerName).toString(), status);
  m_trayIcon->setToolTip(text.isEmpty() ? kAppName : text);
  setTrayIcon();
}

void MainWindow::handleUnrecognisedClient(const QString &clientName)
{
  if (m_ignoredClients.contains(clientName)) {
    qDebug("ignoring %s:", qPrintable(clientName));
    return;
  }

  if (m_newClientPromptShowing || m_serverConfigDialogVisible)
    return;

  if (Settings::value(Settings::Server::ExternalConfig).toBool())
    return;

  if (m_serverConfig.isFull() || m_serverConfig.computerExists(clientName))
    return;

  m_newClientPromptShowing = true;

  showAndActivate();

  if (deskflow::gui::messages::showNewClientPrompt(this, clientName)) {
    serverConnectionConfigureClient(clientName);
  } else {
    m_ignoredClients.insert(clientName);
  }

  m_newClientPromptShowing = false;
}

void MainWindow::handleConnectionRefused(deskflow::core::ConnectionRefusal reason)
{
  if (reason != deskflow::core::ConnectionRefusal::AlreadyConnected)
    return;

  if (!isVisible() || m_clientErrorVisible)
    return;

  m_clientErrorVisible = true;
  showAndActivate();

  const auto address = Settings::value(Settings::Client::RemoteHost).toString();
  messages::showWarning(
      this, tr("%1 refused the connection").arg(address),
      tr("A computer with this name is already connected there. Give this computer a different name in Connection, "
         "and make sure %1 is open only once.")
          .arg(kAppName)
  );

  m_clientErrorVisible = false;
}

void MainWindow::handleMissingKeyboardLayouts(const QString &layouts)
{
  if (Settings::value(Settings::Gui::IgnoreMissingKeyboardLayouts).toBool())
    return;

  QMessageBox msgBox(this);
  msgBox.setIcon(QMessageBox::Warning);
  msgBox.setWindowTitle(tr("Missing keyboard layouts"));
  msgBox.setText(tr("Some keyboard layouts are missing on this computer"));
  msgBox.setInformativeText(
      tr("Typing in these layouts of the other computer may give wrong characters until you install them here:\n\n%1")
          .arg(layouts)
  );

  auto *checkBox = new QCheckBox(tr("Don't show this again"), &msgBox);
  msgBox.setCheckBox(checkBox);
  msgBox.exec();

  if (checkBox->isChecked()) {
    Settings::setValue(Settings::Gui::IgnoreMissingKeyboardLayouts, true);
  }
}

void MainWindow::handlePeerFingerprint(const QString &fingerprint)
{
  const auto sha256Text = QString(fingerprint).remove(':');
  const Fingerprint sha256 = {QCryptographicHash::Sha256, QByteArray::fromHex(sha256Text.toLatin1())};

  const bool isClient = m_coreProcess.mode() == CoreMode::Client;
  if ((isClient && m_checkedServers.contains(sha256Text)) || (!isClient && m_checkedClients.contains(sha256Text))) {
    qDebug("ignoring fingerprint, already handled");
    return;
  }

  FingerprintDatabase db;
  db.read(trustedFingerprintDatabase());

  if (db.isTrusted(sha256)) {
    qDebug("fingerprint is trusted");
    return;
  }

  if (isClient) {
    m_checkedServers.append(sha256Text);
    m_coreProcess.stop();
  } else {
    m_checkedClients.append(sha256Text);
  }

  auto mode = isClient ? FingerprintDialogMode::Client : FingerprintDialogMode::Server;
  FingerprintDialog fingerprintDialog(this, m_fingerprint, mode, sha256);

  if (fingerprintDialog.exec() == QDialog::Accepted) {
    db.addTrusted(sha256);
    if (!db.write(trustedFingerprintDatabase())) {
      qCritical().noquote() << "unable to write fingerprint to db:" << trustedFingerprintDatabase();
      m_coreProcess.stop();
      return;
    }
    if (isClient) {
      m_checkedServers.removeAll(sha256Text);
      m_coreProcess.start();
    } else {
      m_checkedClients.removeAll(sha256Text);
    }
  }
}

bool MainWindow::maybeHideToTray()
{
  if (!Settings::value(Settings::Gui::CloseToTray).toBool()) {
    return false;
  }

  if (Settings::value(Settings::Gui::CloseReminder).toBool()) {
    messages::showCloseReminder(this);
    Settings::setValue(Settings::Gui::CloseReminder, false);
  }
  Settings::setValue(Settings::Gui::WindowGeometry, geometry());
  qDebug() << "hiding to tray";
  hide();
  return true;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
  if (event->spontaneous() && maybeHideToTray()) {
    event->ignore();
    return;
  }

  if (m_saveOnExit) {
    Settings::setValue(Settings::Gui::WindowGeometry, geometry());
    Settings::setValue(Settings::Gui::AutoStartCore, m_coreProcess.isStarted());
  }
  qDebug() << "quitting application";

  // any connected dock view acitons will be triggered
  // disconnect them before accepting the event
  disconnect(m_logDock->toggleViewAction(), &QAction::toggled, nullptr, nullptr);

  event->accept();
  QApplication::quit();
}

void MainWindow::showFirstConnectedMessage()
{
  if (Settings::value(Settings::Gui::ShownFirstConnectedMessage).toBool())
    return;
  Settings::setValue(Settings::Gui::ShownFirstConnectedMessage, true);
  messages::showFirstConnectedMessage(this);
}

void MainWindow::updateStatus()
{
  using enum ProcessState;
  const auto process = m_coreProcess.processState();
  if (process == Stopped || process == Started)
    updateNetworkInfo();
  refreshPanel();
}

void MainWindow::coreProcessStateChanged(ProcessState state)
{
  using enum ProcessState;
  if (state != Started) {
    m_audioState.clear();
    m_microphoneState.clear();
  }
  updateStatus();
  if (state != Started) {
    if (state == Stopped || state == Stopping) {
      m_clients.clear();
      refreshPanel();
    }
    setCursorLock({});
  }
  if (state == Started) {
    qDebug() << "recording that core has started";
    Settings::setValue(Settings::Gui::AutoStartCore, true);
    if (m_coreProcess.mode() == CoreMode::Server &&
        !Settings::value(Settings::Gui::ShownServerFirstStartMessage).toBool()) {
      qDebug() << "starting core server for first time";
      messages::showFirstServerStartMessage(this);
      Settings::setValue(Settings::Gui::ShownServerFirstStartMessage, true);
    }
  }

  if (state == Started || state == Starting || state == RetryPending) {
    m_actionStartCore->setVisible(false);
    m_actionRestartCore->setVisible(true);
    m_actionStopCore->setEnabled(true);

    if (state == Starting) {
      Settings::save();
    }

  } else {
    m_actionStartCore->setVisible(true);
    m_actionRestartCore->setVisible(false);
    m_actionStopCore->setEnabled(false);
  }
  updateModeControlLabels();
}

void MainWindow::coreConnectionStateChanged(ConnectionState state)
{
  qDebug() << "core connection state changed:" << static_cast<int>(state);
  if (state != ConnectionState::Connected) {
    m_audioState.clear();
    m_microphoneState.clear();
  }

  updateStatus();

  // always assume connection is not secure when connection changes
  // to anything except connected. the only way the padlock shows is
  // when the correct TLS version string is detected.
  if (state != ConnectionState::Connected) {
    secureSocket(false);
  } else {
    if (m_coreProcess.mode() == CoreMode::Client) {
      if (const auto host = Settings::value(Settings::Client::RemoteHost).toString(); !host.isEmpty()) {
        QStringList recentHosts = Settings::value(Settings::Client::RecentRemoteHosts).toStringList();
        if (recentHosts.isEmpty() || recentHosts.first() != host) {
          recentHosts.removeAll(host);
          recentHosts.prepend(host);
          while (recentHosts.size() > 10) {
            recentHosts.removeLast();
          }
          Settings::setValue(Settings::Client::RecentRemoteHosts, recentHosts);
        }
      }
    }
    if (isVisible()) {
      showFirstConnectedMessage();
    }
  }
}

void MainWindow::updateFingerprintButton()
{
  m_panel->setFingerprintAvailable(TlsUtility::isEnabled() && !m_fingerprint.data.isEmpty());
}

void MainWindow::hide()
{
#ifdef Q_OS_MACOS
  macOSNativeHide();
#else
  QMainWindow::hide();
#endif
  m_actionRestore->setVisible(true);
  m_actionMinimize->setVisible(false);
}

void MainWindow::changeEvent(QEvent *e)
{
  QMainWindow::changeEvent(e);
  if (e->type() == QEvent::PaletteChange) {
    updateIconTheme();
    setWindowIcon(QIcon::fromTheme(kRevFqdnName));
    setTrayIcon();
  } else if (e->type() == QEvent::LanguageChange) {
    ui->retranslateUi(m_setup);
    updateModeControlLabels();
    updateNetworkInfo();
    updateStatus();
    serverClientsChanged({});
    updateText();
    if (m_checkUpdates) {
      m_checkUpdates->setText(tr("Check for Updates…"));
      updateUpdaterControls();
    }
  }
}

void MainWindow::updateText()
{
  m_menuFile->setTitle(tr("&File"));
  m_menuEdit->setTitle(tr("&Edit"));
  m_menuView->setTitle(tr("&View"));
  m_menuHelp->setTitle(tr("&Help"));

  m_actionMinimize->setText(deskflow::platform::isMac() ? tr("&Hide window") : tr("&Minimize to tray"));
  m_actionQuit->setText(tr("&Quit"));
  m_actionTrayQuit->setText(tr("&Quit"));
  //: %1 will be the replaced with the appname
  m_actionRestore->setText(tr("&Open %1").arg(kAppName));
  m_actionSettings->setText(tr("&Preferences…"));
  m_actionStartCore->setText(tr("&Start"));
  m_actionRestartCore->setText(tr("Rest&art"));
  m_actionStopCore->setText(tr("Pause"));
  //: %1 will be the replaced with the appname
  m_actionAbout->setText(tr("About %1").arg(kAppName));

  m_actionShowHelp->setText(tr("%1 &Help").arg(kAppName));

  //: start / restart core shortcut
  m_actionStartCore->setShortcut(QKeySequence(tr("Ctrl+S")));
  m_actionRestartCore->setShortcut(QKeySequence(tr("Ctrl+S")));

  //: stop core shortcut
  m_actionStopCore->setShortcut(QKeySequence(tr("Ctrl+T")));

  if (deskflow::platform::isWindows()) {
    //: Quit shortcut
    m_actionQuit->setShortcut(QKeySequence(tr("Ctrl+Q")));
    m_actionTrayQuit->setShortcut(QKeySequence(tr("Ctrl+Q")));
  }
}

void MainWindow::showConfigureServer(const QString &message)
{
  ServerConfigDialog dialog(this, serverConfig());
  dialog.message(message);
  if (dialog.exec() == QDialog::Accepted) {
    refreshPanel();
    if (m_coreProcess.isStarted())
      m_coreProcess.restart();
  }
}

void MainWindow::showConfigureClient()
{
  ClientConfigDialog dialog(this);
  if (dialog.exec() == QDialog::Accepted) {
    applyConfig();
    if (m_coreProcess.isStarted()) {
      m_coreProcess.restart();
    }
  }
}

void MainWindow::secureSocket(bool secureSocket)
{
  m_secureSocket = secureSocket;
  refreshPanel();
}

void MainWindow::updateComputerName()
{
  m_serverConfig.updateServerName();
}

void MainWindow::showAndActivate()
{
  const auto wasVisible = isVisible();
#ifdef Q_OS_MACOS
  forceAppActive();
#endif
  showNormal();
  raise();
  activateWindow();
  m_actionRestore->setVisible(false);
  m_actionMinimize->setVisible(true);
  if (!wasVisible)
    restoreWindow();
}

QString MainWindow::trustedFingerprintDatabase() const
{
  const bool isClient = m_coreProcess.mode() == CoreMode::Client;
  return isClient ? Settings::tlsTrustedServersDb() : Settings::tlsTrustedClientsDb();
}

bool MainWindow::generateCertificate()
{
  const auto certificate = Settings::value(Settings::Security::Certificate).toString();
  if (!QFile::exists(certificate) && !TlsUtility::generateCertificate()) {
    return false;
  }

  m_fingerprint = {QCryptographicHash::Sha256, TlsUtility::certFingerprint()};
  updateFingerprintButton();
  return true;
}

void MainWindow::serverClientsChanged(const QStringList &clients)
{
  if (m_coreProcess.mode() != CoreMode::Server || m_coreProcess.processState() == ProcessState::Stopped)
    return;
  m_clients = clients;
  refreshPanel();
}

void MainWindow::daemonIpcClientConnectionFailed()
{
  if (deskflow::gui::messages::showDaemonOffline(this)) {
    m_coreProcess.retryDaemon();
  }
}

void MainWindow::toggleCanRunCore(bool enableButtons)
{
  const bool isStarted = m_coreProcess.isStarted();
  m_actionStartCore->setEnabled(enableButtons);
  m_actionStopCore->setEnabled(enableButtons && isStarted);
}

void MainWindow::updateIpLabel(const QStringList &addresses)
{
  const auto mode = m_coreProcess.mode();
  if (mode != CoreMode::Server)
    return;

  const bool serverStarted = m_coreProcess.isStarted();
  const bool fixedIP = !Settings::value(Settings::Core::Interface).toString().isEmpty();

  if ((!fixedIP && addresses.isEmpty() && !serverStarted) || (serverStarted && m_serverStartSuggestedIP.isEmpty())) {
    showAddress({}, tr("No network address found. Check that this computer is online."));
    return;
  }

  const bool filterIpList = (serverStarted || fixedIP);
  const QRegularExpression ipListFilter(filterIpList ? QStringLiteral("(%1)").arg(m_serverStartIPs.join("|")) : "");
  const QStringList ipList = addresses.filter(ipListFilter);

  bool IPValid = true;
  if ((filterIpList && (m_serverStartSuggestedIP != m_currentIpAddress)) ||
      !ipList.contains(m_serverStartSuggestedIP)) {
    IPValid = !ipList.isEmpty();
  }

  if (!IPValid) {
    showAddress(
        m_serverStartSuggestedIP, tr("This address is no longer in use here. Reconnect to pick up the new one.")
    );
    return;
  }

  m_currentIpAddress = ipList.first();
  showAddress(m_currentIpAddress);
  if (ipList.count() > 1 && !fixedIP)
    ui->lblIpAddresses->setToolTip(tr("Other addresses to try:\n%1").arg(ipList.mid(1).join('\n')));
}

void MainWindow::showAddress(const QString &address, const QString &problem)
{
  ui->lblIpAddresses->setText(address.isEmpty() ? tr("Not available") : address);
  ui->lblIpAddresses->setToolTip({});
  ui->btnCopyAddress->setVisible(!address.isEmpty());
  ui->btnCopyAddress->setText(tr("Copy"));
  ui->serverTip->setText(
      problem.isEmpty() ? tr("On the other computer, choose Receive and enter this address.") : problem
  );
  theme::setRole(ui->serverTip, problem.isEmpty() ? QStringLiteral("muted") : QStringLiteral("warning"));
}

void MainWindow::setHelpFilePath()
{
  const QString appPath = QCoreApplication::applicationDirPath();
  auto buildPath = QString("%1/../docs/HelpMain.md").arg(appPath);
  auto installPath = QString("%1/../share/doc/%2/HelpMain.md").arg(appPath, kAppId);
  if (deskflow::platform::isMac()) {
    installPath = QString("%1/../Resources/docs/HelpMain.md").arg(appPath);
    buildPath = QString("%1/../../../../docs/HelpMain.md").arg(appPath);
  } else if (deskflow::platform::isWindows()) {
    installPath = QString("%1/docs/HelpMain.md").arg(appPath);
  }

  buildPath = QDir::cleanPath(buildPath);
  installPath = QDir::cleanPath(installPath);

  if (QFile::exists(installPath))
    m_helpPath = QUrl::fromLocalFile(installPath);
  else if (QFile::exists(buildPath))
    m_helpPath = QUrl::fromLocalFile(buildPath);
  else
    m_helpPath = kUrlHelp;
}

void MainWindow::showHelpViewer() const
{
  if (m_helpPath.isLocalFile()) {
    HelpDialog dialogHelp(this->centralWidget(), m_helpPath);
    dialogHelp.exec();
  } else {
    QDesktopServices::openUrl(m_helpPath);
  }
}

bool MainWindow::canRunCore() const
{
  return coreMode() == CoreMode::Server ||
         (coreMode() == CoreMode::Client &&
          !Settings::value(Settings::Client::RemoteHost).toString().trimmed().isEmpty());
}

void MainWindow::setupPanel()
{
  connect(m_panel, &QuickPanel::settingsRequested, this, &MainWindow::openSettings);
  connect(m_panel, &QuickPanel::fingerprintRequested, this, &MainWindow::showMyFingerprint);
  connect(m_panel, &QuickPanel::logsRequested, m_logDock->toggleViewAction(), &QAction::trigger);
  // the window follows its rows as they come and go, unless the log shares it
  connect(
      m_panel, &QuickPanel::contentHeightChanged, this,
      [this] {
        if (m_logDock->isHidden() || m_logDock->isFloating())
          adjustSize();
      },
      Qt::QueuedConnection
  );
  connect(m_panel, &QuickPanel::setupRequested, this, &MainWindow::openSetup);
  connect(m_panel, &QuickPanel::layoutRequested, this, &MainWindow::openLayout);
  connect(m_panel, &QuickPanel::gameRequested, this, &MainWindow::openGameLock);
  connect(m_panel, &QuickPanel::toggleSharing, this, [this] {
    if (!canRunCore())
      openSetup();
    else if (m_coreProcess.processState() == ProcessState::Stopped)
      startCore();
    else
      stopCore();
  });
  connect(m_panel, &QuickPanel::updateRequested, this, [this] {
    if (m_updater.state().phase() == update::Phase::Available)
      m_updater.download();
    else
      m_updater.check(true);
  });
  connect(m_panel, &QuickPanel::microphoneChanged, this, [this](bool enabled, const QString &device) {
    const auto mode = coreMode();
    const auto target = Settings::audioTarget();
    auto apply = [this, mode, target, enabled, device] {
      if (!Settings::isWritable() || mode != coreMode() || target != Settings::audioTarget()) {
        refreshPanel();
        return;
      }
      if (mode == CoreMode::Client) {
        if (device == Settings::value(Settings::Client::MicrophoneDevice).toString() &&
            (enabled ? target : QString()) == Settings::value(Settings::Client::MicrophoneTarget).toString())
          return;
        if (!device.isEmpty())
          Settings::setValue(Settings::Client::MicrophoneDevice, device);
        Settings::setValue(Settings::Client::MicrophoneTarget, enabled ? target : QString());
      } else if (mode == CoreMode::Server) {
        Settings::setValue(Settings::Server::ReceiveMicrophone, enabled);
      }
      m_microphoneState.clear();
      refreshPanel();
    };
#ifdef Q_OS_MACOS
    if (enabled && mode == CoreMode::Client &&
        Settings::value(Settings::Client::MicrophoneTarget).toString() != target) {
      refreshPanel();
      deskflow::audio::requestMicrophoneAccess([window = QPointer<MainWindow>(this), apply](bool granted) {
        if (!window)
          return;
        if (granted)
          apply();
        else
          QMessageBox::warning(
              window, tr("Microphone access"),
              tr("Allow Seamline in System Settings → Privacy & Security → Microphone, then turn sharing on again.")
          );
      });
      return;
    }
#endif
    apply();
  });
  connect(m_panel, &QuickPanel::audioChanged, this, [this](bool enabled) {
    if (!Settings::isWritable()) {
      refreshPanel();
      return;
    }
    if (coreMode() == CoreMode::Client)
      Settings::setValue(Settings::Client::AudioTarget, enabled ? Settings::audioTarget() : QString());
    else if (coreMode() == CoreMode::Server)
      Settings::setValue(Settings::Server::PlayAudio, enabled);
    Settings::save(false);
    m_audioState.clear();
    refreshPanel();
    if (m_coreProcess.processState() != ProcessState::Stopped)
      resetCore();
  });
  connect(m_panel, &QuickPanel::clipboardChanged, this, [this](bool enabled) {
    if (!Settings::isWritable() || m_serverConfig.useExternalConfig()) {
      refreshPanel();
      return;
    }
    Settings::setValue(Settings::Server::XdpRestoreToken, QString());
    Settings::setValue(Settings::Server::XdpClipboardRetried, false);
    if (enabled && !Settings::value(Settings::Server::ClipboardSize).toUInt())
      Settings::setValue(Settings::Server::ClipboardSize, Settings::defaultValue(Settings::Server::ClipboardSize));
    Settings::setValue(Settings::Server::EnableClipboard, enabled);
    Settings::save(false);
    if (m_coreProcess.isStarted())
      resetCore();
  });
  connect(ui->btnCopyAddress, &QPushButton::clicked, this, [this] {
    QGuiApplication::clipboard()->setText(ui->lblIpAddresses->text());
    ui->btnCopyAddress->setText(tr("Copied"));
  });
  connect(ui->btnCancel, &QPushButton::clicked, m_setup, &QDialog::reject);
  connect(ui->btnApply, &QPushButton::clicked, m_setup, &QDialog::accept);
  connect(Settings::instance(), &Settings::settingsWritableChanged, this, &MainWindow::refreshPanel);
}

void MainWindow::refreshPanel()
{
  const auto state = m_coreProcess.processState();
  if (m_setup->isVisible())
    refreshSetup();
  m_panel->refresh(
      m_serverConfig, coreMode(), state, m_coreProcess.connectionState(), m_clients, m_cursorLock, m_secureSocket,
      m_audioState, m_microphoneState
  );
}

void MainWindow::refreshSetup()
{
  const bool server = ui->rbModeServer->isChecked();
  const bool client = ui->rbModeClient->isChecked();
  const auto state = m_coreProcess.processState();
  const auto name = ui->lineEditName->text();
  const bool renamed = name != Settings::value(Settings::Core::ComputerName).toString();
  const auto host = ui->cbHostname->currentText().trimmed();
  const bool changed =
      renamed || (server && coreMode() != CoreMode::Server) ||
      (client && (coreMode() != CoreMode::Client || host != Settings::value(Settings::Client::RemoteHost).toString()));
  const bool writable = Settings::isWritable();
  const bool active = state != ProcessState::Stopped;
  const bool busy = state == ProcessState::Starting || state == ProcessState::Stopping;
  const bool invalidName =
      renamed && (name.isEmpty() || !ui->lineEditName->hasAcceptableInput() || serverConfig().computerExists(name));

  ui->serverOptions->setVisible(server);
  ui->clientOptions->setVisible(client);
  ui->lblNoMode->setVisible(!server && !client);
  ui->rbModeServer->setEnabled(writable);
  ui->rbModeClient->setEnabled(writable);
  ui->cbHostname->setEnabled(writable);
  ui->lineEditName->setReadOnly(!writable);
  ui->btnConfigureServer->setVisible(coreMode() == CoreMode::Server && !changed);
  ui->btnSaveServerConfig->setVisible(coreMode() == CoreMode::Server && !changed);
  ui->btnConfigureClient->setVisible(coreMode() == CoreMode::Client && !changed);
  if (server && coreMode() != CoreMode::Server) {
    const auto bound = Settings::value(Settings::Core::Interface).toString();
    const auto ip = bound.isEmpty() ? NetworkMonitor::validAddresses().value(0) : bound;
    showAddress(ip, ip.isEmpty() ? tr("No network address found. Check that this computer is online.") : QString());
  }
  QString hint;
  if (!writable)
    hint = tr("Settings are read-only.");
  else if (invalidName)
    hint = tr("Enter a unique computer name.");
  else if (active && changed)
    hint = tr("Applying changes briefly interrupts the connection.");
  ui->pauseTip->setText(hint);
  ui->pauseTip->setVisible(!hint.isEmpty());
  ui->btnApply->setEnabled(
      writable && !busy && !invalidName && (server || (client && !host.isEmpty())) && (!active || changed)
  );
  ui->btnApply->setText(active ? tr("Apply and reconnect") : server ? tr("Start sharing") : tr("Connect"));
}

void MainWindow::openSetup()
{
  // The dialog is a draft. A reconnect or a cancelled edit must never
  // overwrite the running role, address or computer name.
  ui->lineEditName->setText(Settings::value(Settings::Core::ComputerName).toString());
  ui->cbHostname->clear();
  ui->cbHostname->addItems(Settings::value(Settings::Client::RecentRemoteHosts).toStringList());
  ui->cbHostname->setCurrentText(Settings::value(Settings::Client::RemoteHost).toString());
  for (auto *button : {ui->rbModeServer, ui->rbModeClient}) {
    button->setAutoExclusive(false);
    button->setChecked(false);
    button->setAutoExclusive(true);
  }
  ui->rbModeServer->setChecked(coreMode() == CoreMode::Server);
  ui->rbModeClient->setChecked(coreMode() == CoreMode::Client);
  updateNetworkInfo();
  refreshSetup();
  if (m_setup->exec() != QDialog::Accepted || !ui->btnApply->isEnabled() || !Settings::isWritable())
    return;
  const auto mode = ui->rbModeServer->isChecked() ? CoreMode::Server : CoreMode::Client;
  const bool restart = m_coreProcess.processState() != ProcessState::Stopped;
  if (restart && mode == CoreMode::Server && coreMode() != CoreMode::Server) {
    m_serverStartIPs = NetworkMonitor::validAddresses();
    m_serverStartSuggestedIP = m_serverStartIPs.value(0);
  }
  if (mode != coreMode() ||
      ui->cbHostname->currentText().trimmed() != Settings::value(Settings::Client::RemoteHost).toString()) {
    Settings::setValue(Settings::Client::AudioTarget, QString());
    Settings::setValue(Settings::Client::MicrophoneTarget, QString());
  }
  Settings::setValue(Settings::Core::CoreMode, mode);
  if (mode == CoreMode::Client)
    Settings::setValue(Settings::Client::RemoteHost, ui->cbHostname->currentText().trimmed());
  Settings::setValue(Settings::Core::ComputerName, ui->lineEditName->text());
  Settings::save();
  applyConfig();
  if (restart)
    resetCore();
  else
    startCore();
  if (m_logDock->isHidden())
    adjustSize();
}

void MainWindow::openLayout()
{
  if (coreMode() != CoreMode::Server)
    return;
  m_serverConfigDialogVisible = true;
  const auto result = chooseDisplayLayout(this, m_serverConfig);
  if (result == LayoutResult::Advanced)
    showConfigureServer({});
  if (result == LayoutResult::Changed) {
    Settings::save();
    refreshPanel();
    if (m_coreProcess.isStarted())
      resetCore();
  }
  m_serverConfigDialogVisible = false;
}

void MainWindow::openGameLock()
{
  if (editGameRules(this)) {
    Settings::save(false);
    refreshPanel();
    if (m_coreProcess.isStarted())
      resetCore();
  }
}
