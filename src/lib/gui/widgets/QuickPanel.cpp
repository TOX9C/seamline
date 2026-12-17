/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "QuickPanel.h"
#include "AudioControls.h"
#include "PanelParts.h"
#include "Symbols.h"
#include "common/PlatformInfo.h"
#include "gui/Theme.h"
#include "gui/config/ServerConfig.h"
#include "gui/update/Updater.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QLabel>
#include <QOperatingSystemVersion>
#include <QPushButton>
#include <QShowEvent>
#include <QStyle>
#include <QStyleHints>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace deskflow::gui {
namespace {

//! How wide the headline and the line under it may grow before they are cut short
constexpr int kSummaryWidth = 200;
//! What holds the cursor, in words: the app without its path or ".exe"
QString lockDetail(const QString &reason)
{
  if (reason == QStringLiteral("manual"))
    return QuickPanel::tr("Locked by you");
  const auto app = reason.startsWith(QStringLiteral("game: ")) ? reason.mid(6) : reason;
  return app.isEmpty() ? QuickPanel::tr("Staying on this computer")
                       : QuickPanel::tr("Held by %1").arg(QuickPanel::appName(app));
}

} // namespace

QString QuickPanel::appName(const QString &executable)
{
  static const QHash<QString, QString> kNames{
      {"chrome.exe", "Google Chrome"},
      {"msedge.exe", "Microsoft Edge"},
      {"firefox.exe", "Firefox"},
      {"brave.exe", "Brave"},
      {"opera.exe", "Opera"},
      {"vlc.exe", "VLC"},
      {"mpv.exe", "mpv"},
  };
  const auto known = kNames.constFind(executable.toLower());
  if (known != kNames.constEnd())
    return *known;
  return executable.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive) ? executable.chopped(4) : executable;
}

void QuickPanel::refreshAppearance()
{
  setStyleSheet(theme::css(QStringLiteral(R"(
   #quickPanel { background:@window; }
   #quickPanel QLabel { font-size:13px; }
   #quickPanel QWidget#connection, #quickPanel QWidget#levels, #quickPanel QWidget#toolbar {
     background:@card; border-radius:12px;
   }
   #quickPanel QLabel#status { font-size:15px; font-weight:600; }
   #quickPanel QLabel#detail { font-size:12px; color:@muted; }
   #quickPanel QPushButton[role="tile"] { background:@card; border:1px solid transparent; border-radius:14px; padding:0; }
   #quickPanel QPushButton[role="tile"]:hover { background:@hover; }
   #quickPanel QPushButton[role="tile"]:focus { border-color:@accent; }
   #quickPanel QPushButton[role="tileOn"] { background:@primary; border:1px solid @primary; border-radius:14px; padding:0; }
   #quickPanel QPushButton[role="tileOn"]:hover { background:@pressed; border-color:@pressed; }
   #quickPanel QPushButton[role="tileOn"]:focus { border-color:white; }
   #quickPanel QLabel#tileTitle { font-size:13px; font-weight:600; }
   #quickPanel QLabel#tileDetail { font-size:12px; color:@muted; }
   #quickPanel QLabel#tileDetail[role="warning"] { color:@warning; }
   #quickPanel QLabel#tileDetail[role="danger"] { color:@danger; }
   #quickPanel QPushButton[role="tileOn"] QLabel#tileTitle { color:white; }
   #quickPanel QPushButton[role="tileOn"] QLabel#tileDetail { color:rgba(255, 255, 255, 215); }
   #quickPanel QLabel#tileTitle:disabled, #quickPanel QLabel#tileDetail:disabled { color:@disabled; }
   #quickPanel QComboBox { background:@tint; border-color:transparent; font-size:13px; }
   #quickPanel QComboBox:hover { border-color:@field; }
   #quickPanel QComboBox:focus { border-color:@accent; }
   #quickPanel QPushButton#appMixer { color:@ink; background:@button; border-color:@buttonLine; padding:4px 10px; font-size:12px; }
   #quickPanel QPushButton#appMixer:hover { background:@buttonHover; }
   #quickPanel QPushButton#toggle { font-weight:600; padding:5px 14px; }
   #quickPanel QPushButton#toggle:focus { border-color:@accent; }
   #quickPanel QPushButton#toggle:disabled { color:@disabled; }
   #quickPanel QPushButton#toggle[role="start"] { color:white; background:@primary; border-color:@primary; }
   #quickPanel QPushButton#toggle[role="start"]:hover { background:@pressed; }
   #quickPanel QToolButton {
     color:@muted; background:transparent; border:1px solid transparent; border-radius:9px;
     font-size:11px; padding:6px 0 5px 0;
   }
   #quickPanel QToolButton:hover { color:@ink; background:@hover; }
   #quickPanel QToolButton:focus { border-color:@accent; }
   #quickPanel QToolButton:disabled { color:@disabled; }
   #quickPanel QToolButton[tone="action"] { color:@accent; font-weight:600; }
   #quickPanel QToolButton[tone="danger"] { color:@danger; }
  )")));
  m_volumeIcon->setPixmap(symbolPixmap(Symbol::Audio, 16, "@muted"));
  m_inputIcon->setPixmap(symbolPixmap(Symbol::Microphone, 16, "@muted"));
  for (auto *tile : {m_game, m_layout, m_clipboard, m_sendAudio, m_playAudio, m_microphone})
    tile->refreshAppearance();
  for (auto *tool : {m_setup, m_security, m_update, m_logs, m_settings})
    tool->refreshAppearance();
}

void QuickPanel::arrangeTiles()
{
  QList<PanelTile *> shown;
  for (auto *tile : {m_game, m_layout, m_clipboard, m_sendAudio, m_playAudio, m_microphone}) {
    m_tiles->removeWidget(tile);
    if (!tile->isHidden())
      shown << tile;
  }
  for (qsizetype i = 0; i < shown.size(); ++i) {
    // a tile left over at the end takes the whole row rather than leave a hole beside it
    const bool alone = i == shown.size() - 1 && i % 2 == 0;
    m_tiles->addWidget(shown.at(i), static_cast<int>(i / 2), static_cast<int>(i % 2), 1, alone ? 2 : 1);
  }
  m_sharing->setVisible(!shown.isEmpty());
}

bool QuickPanel::event(QEvent *event)
{
  const bool handled = QWidget::event(event);
  if (event->type() == QEvent::LayoutRequest && sizeHint().height() != m_contentHeight) {
    m_contentHeight = sizeHint().height();
    Q_EMIT contentHeightChanged();
  }
  return handled;
}

void QuickPanel::showEvent(QShowEvent *event)
{
  QWidget::showEvent(event);
  // without this the first button opens with a focus ring that nobody asked for
  setFocus();
}

QuickPanel::QuickPanel(QWidget *parent) : QWidget(parent)
{
  setObjectName("quickPanel");
  setAttribute(Qt::WA_StyledBackground);
  setFocusPolicy(Qt::ClickFocus);
  setMinimumWidth(380);
  auto *body = new QVBoxLayout(this);
  body->setContentsMargins(14, 8, 14, 12);
  body->setSpacing(10);
  m_connection = new QWidget(this);
  m_connection->setObjectName("connection");
  m_connection->setAttribute(Qt::WA_StyledBackground);
  body->addWidget(m_connection);
  auto *summary = new QHBoxLayout(m_connection);
  summary->setContentsMargins(14, 14, 12, 14);
  summary->setSpacing(10);
  m_dot = new StatusDot(this);
  summary->addWidget(m_dot, 0, Qt::AlignVCenter);
  auto *labels = new QVBoxLayout;
  labels->setSpacing(1);
  m_status = new QLabel(this);
  m_status->setObjectName("status");
  m_status->setTextFormat(Qt::PlainText);
  m_status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  m_detail = new QLabel(this);
  m_detail->setObjectName("detail");
  m_detail->setTextFormat(Qt::PlainText);
  m_detail->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  labels->addWidget(m_status);
  labels->addWidget(m_detail);
  summary->addLayout(labels, 1);
  m_toggle = new QPushButton(this);
  m_toggle->setObjectName("toggle");
  summary->addWidget(m_toggle, 0, Qt::AlignVCenter);
  connect(m_toggle, &QPushButton::clicked, this, &QuickPanel::toggleSharing);
  m_sharing = new QWidget(this);
  m_tiles = new QGridLayout(m_sharing);
  m_tiles->setContentsMargins(0, 0, 0, 0);
  m_tiles->setSpacing(8);
  m_tiles->setColumnStretch(0, 1);
  m_tiles->setColumnStretch(1, 1);
  body->addWidget(m_sharing);
  m_game = new PanelTile(Symbol::Game, tr("Game Lock"), false, m_sharing);
  m_layout = new PanelTile(Symbol::Display, tr("Display layout"), false, m_sharing);
  m_layout->setObjectName("displayLayout");
  m_clipboard = new PanelTile(Symbol::Clipboard, tr("Share clipboard"), true, m_sharing);
  m_clipboard->setObjectName("clipboard");
  m_clipboard->setChecked(true);
  m_sendAudio = new PanelTile(Symbol::Audio, tr("Send system audio"), true, m_sharing);
  m_playAudio = new PanelTile(Symbol::Audio, tr("Play client audio"), true, m_sharing);
  for (auto *tile : {m_sendAudio, m_playAudio})
    connect(tile, &QPushButton::clicked, this, &QuickPanel::audioChanged);
  m_microphone = new PanelTile(
      Symbol::Microphone, deskflow::platform::isWindows() ? tr("Receive microphone") : tr("Share microphone"), true,
      m_sharing
  );
  m_microphone->setObjectName("microphone");
  // each refresh shows the tiles that apply and places them; until then none is on screen
  for (auto *tile : {m_game, m_layout, m_clipboard, m_sendAudio, m_playAudio, m_microphone})
    tile->hide();
  m_levels = new QWidget(this);
  m_levels->setObjectName("levels");
  m_levels->setAttribute(Qt::WA_StyledBackground);
  auto *levels = new QVBoxLayout(m_levels);
  levels->setContentsMargins(12, 10, 12, 10);
  levels->setSpacing(10);
  body->addWidget(m_levels);
  const auto levelRow = [this, levels](QWidget *control, QLabel *&icon) {
    auto *row = new QWidget(m_levels);
    auto *line = new QHBoxLayout(row);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(10);
    icon = new QLabel(row);
    line->addWidget(icon);
    line->addWidget(control, 1);
    levels->addWidget(row);
    return row;
  };
  m_audioControls = new AudioControls(this);
  m_volumeRow = levelRow(m_audioControls, m_volumeIcon);
  m_input = new QComboBox(this);
  m_input->setObjectName("microphoneDevice");
  m_input->setAccessibleName(tr("Microphone input"));
  m_input->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  m_inputRow = levelRow(m_input, m_inputIcon);
  connect(m_microphone, &QPushButton::clicked, this, [this](bool enabled) {
    Q_EMIT microphoneChanged(enabled, m_input->currentData().toString());
  });
  connect(m_input, &QComboBox::activated, this, [this] {
    if (m_input->currentData().isValid())
      Q_EMIT microphoneChanged(m_microphone->isChecked(), m_input->currentData().toString());
  });
#ifdef Q_OS_MACOS
  auto *devices = new QTimer(this);
  connect(devices, &QTimer::timeout, this, [this] {
    if (m_input->isVisible() && !m_input->view()->isVisible()) {
      const auto devices = audio::microphones();
      if (devices != m_devices) {
        m_devices = devices;
        m_input->clear();
      }
      refreshMicrophone();
    }
  });
  devices->start(2000);
#endif
  connect(m_game, &QPushButton::clicked, this, &QuickPanel::gameRequested);
  connect(m_layout, &QPushButton::clicked, this, &QuickPanel::layoutRequested);
  connect(m_clipboard, &QPushButton::clicked, this, &QuickPanel::clipboardChanged);
  // spare height goes here, so the bar stays at the bottom
  body->addStretch(1);
  auto *bar = new QWidget(this);
  bar->setObjectName("toolbar");
  bar->setAttribute(Qt::WA_StyledBackground);
  auto *tools = new QHBoxLayout(bar);
  tools->setContentsMargins(4, 4, 4, 4);
  tools->setSpacing(2);
  m_setup = new PanelTool(Symbol::Setup, tr("Connection"), bar);
  connect(m_setup, &QToolButton::clicked, this, &QuickPanel::setupRequested);
  m_security = new PanelTool(Symbol::Shield, tr("Security"), bar);
  connect(m_security, &QToolButton::clicked, this, &QuickPanel::fingerprintRequested);
  m_update = new PanelTool(Symbol::Update, tr("Software update"), bar);
  m_update->setVisible(update::Updater::supported());
  connect(m_update, &QToolButton::clicked, this, &QuickPanel::updateRequested);
  m_logs = new PanelTool(Symbol::Logs, tr("Logs"), bar);
  m_logs->setToolTip(tr("Show or hide the log"));
  connect(m_logs, &QToolButton::clicked, this, &QuickPanel::logsRequested);
  m_settings = new PanelTool(Symbol::Gear, tr("Settings"), bar);
  m_settings->setAccessibleName(tr("Preferences"));
  m_settings->setToolTip(tr("Preferences"));
  connect(m_settings, &QToolButton::clicked, this, &QuickPanel::settingsRequested);
  for (auto *tool : {m_setup, m_security, m_update, m_logs, m_settings})
    tools->addWidget(tool);
  body->addWidget(bar);
  refreshAppearance();
  connect(
      qApp->styleHints(), &QStyleHints::colorSchemeChanged, this, &QuickPanel::refreshAppearance, Qt::QueuedConnection
  );
  for (auto *button : findChildren<QPushButton *>())
    button->setCursor(Qt::PointingHandCursor);
}

void QuickPanel::refresh(
    const ServerConfig &config, Settings::CoreMode mode, core::ProcessState process, core::ConnectionState connection,
    const QStringList &clients, const CursorLockStatus &lock, bool secure, const QString &audioState,
    const QString &microphoneState
)
{
  using enum core::ProcessState;
  const bool server = mode == Settings::CoreMode::Server;
  const bool client = mode == Settings::CoreMode::Client;
  const bool configured =
      server || (client && !Settings::value(Settings::Client::RemoteHost).toString().trimmed().isEmpty());
  const bool running = process == Started || process == RetryPending || process == Starting;
  const bool connected = running && (server ? !clients.isEmpty() : connection == core::ConnectionState::Connected);
  const bool external = server && config.useExternalConfig();
  const bool locked = server && lock.locked;
  QString status;
  if (!configured)
    status = tr("Set up Seamline");
  else if (process == Stopped)
    status = tr("Paused");
  else if (process == Stopping)
    status = tr("Stopping…");
  else if (process == Starting)
    status = tr("Starting…");
  else if (process == RetryPending)
    status = tr("Retrying…");
  else if (connected && locked)
    status = tr("Cursor locked");
  else if (connected)
    status = tr("Connected to %1")
                 .arg(client ? Settings::value(Settings::Client::RemoteHost).toString() : clients.join(", "));
  else if (server)
    status = tr("Waiting for devices");
  else
    status = tr("Connecting…");
  m_status->ensurePolished();
  m_status->setText(m_status->fontMetrics().elidedText(status, Qt::ElideRight, kSummaryWidth));
  m_status->setToolTip(status);
  m_toggle->setEnabled(process != Stopping && process != Starting);
  m_toggle->setText(!configured ? tr("Set up") : running ? tr("Pause") : server ? tr("Start") : tr("Connect"));
  theme::setRole(m_toggle, running ? QString() : QStringLiteral("start"));
  const auto host = Settings::value(Settings::Client::RemoteHost).toString();
  const auto summary = refreshConnection(mode, configured, running, connected, locked, clients);
  QString detail;
  if (!configured)
    detail = tr("Choose which keyboard to use");
  else if (locked)
    detail = lockDetail(lock.reason);
  else if (connected)
    detail = tr("Cross the screen edge to switch");
  else if (!running)
    detail = tr("Nothing is shared right now");
  else
    detail = client ? tr("Looking for %1").arg(host) : tr("Open Seamline on the other computer");
  m_detail->ensurePolished();
  m_detail->setText(m_detail->fontMetrics().elidedText(detail, Qt::ElideMiddle, kSummaryWidth));
  m_detail->setToolTip(connected && !locked ? summary : detail);
  if (server) {
    const auto count = std::ranges::count_if(config.computers(), [](const auto &pc) { return !pc.isNull(); });
    m_layout->setDetail(external ? tr("External file") : count == 1 ? tr("1 display") : tr("%1 displays").arg(count));
  }
  m_setup->setToolTip(server ? tr("Sharing") : client ? tr("Receiving") : tr("Not set up"));
  m_game->setVisible(server && deskflow::platform::isWindows());
  m_game->setDetail(locked ? tr("Locked") : tr("Automatic"), locked ? QStringLiteral("warning") : QString());
  m_game->setToolTip(locked ? lockDetail(lock.reason) : tr("Keep the cursor here in full-screen apps"));
  m_layout->setVisible(server);
  m_clipboard->setVisible(server && !external);
  m_clipboard->setEnabled(Settings::isWritable());
  m_clipboard->setChecked(Settings::value(Settings::Server::EnableClipboard).toBool());
  m_clipboard->setToolTip(tr("Changing clipboard sharing restarts the connection."));
  refreshAudio(client, server, connected, process == Starting || process == Stopping, audioState);
  m_connected = connected;
  m_busy = process == Starting || process == Stopping;
  m_microphoneState = microphoneState;
  m_microphone->setVisible((client && deskflow::platform::isMac()) || (server && deskflow::platform::isWindows()));
  m_input->setVisible(client && deskflow::platform::isMac());
  m_inputRow->setVisible(client && deskflow::platform::isMac());
  refreshMicrophone();
  m_volumeRow->setVisible(!m_audioControls->isHidden());
  m_levels->setVisible(!m_volumeRow->isHidden() || !m_inputRow->isHidden());
  arrangeTiles();
  m_security->setLabel(
      !connected                                                 ? tr("Security")
      : secure                                                   ? tr("Encrypted")
      : Settings::value(Settings::Security::TlsEnabled).toBool() ? tr("TLS enabled")
                                                                 : tr("Unencrypted")
  );
}

QString QuickPanel::refreshConnection(
    Settings::CoreMode mode, bool configured, bool running, bool connected, bool locked, const QStringList &clients
)
{
  using enum StatusDot::Tone;
  QString summary = tr("Not set up");
  if (configured && mode == Settings::CoreMode::Client) {
    const auto host = Settings::value(Settings::Client::RemoteHost).toString();
    summary = connected ? tr("Receiving from %1").arg(host) : tr("Not connected to %1").arg(host);
  } else if (configured) {
    summary = connected ? tr("Sharing with %1").arg(clients.join(", ")) : tr("Not connected");
  }
  m_dot->setTone(!running ? Idle : !connected ? Seeking : locked ? Held : Live);
  m_connection->setAccessibleName(summary);
  return summary;
}

void QuickPanel::refreshMicrophone()
{
  if (m_microphone->isHidden())
    return;
  const bool writable = Settings::isWritable() && !m_busy;
  const bool tls = Settings::value(Settings::Security::TlsEnabled).toBool();
  QString note;
#ifdef Q_OS_MACOS
  if (m_input->view()->isVisible())
    return;
  if (m_input->count() == 0 && m_devices.isEmpty())
    m_devices = audio::microphones();
  const auto saved = Settings::value(Settings::Client::MicrophoneDevice).toString();
  const auto target = Settings::audioTarget();
  const bool send = !target.isEmpty() && Settings::value(Settings::Client::MicrophoneTarget).toString() == target;
  // A missing saved device must never fall back to a different microphone.
  if (m_input->count() == 0) {
    for (const auto &device : m_devices)
      m_input->addItem(device.name, device.id);
  }
  const bool missing = !saved.isEmpty() && m_input->findData(saved) < 0;
  if (missing || m_devices.isEmpty()) {
    if (m_input->count() == 0 || m_input->itemData(0).isValid())
      m_input->insertItem(0, QString());
    m_input->setItemText(0, missing ? tr("Selected microphone unavailable") : tr("No microphones available"));
  } else if (!m_input->itemData(0).isValid())
    m_input->removeItem(0);
  m_input->setCurrentIndex(missing || saved.isEmpty() ? 0 : m_input->findData(saved));
  const bool available = m_input->currentData().isValid();
  m_input->setEnabled(writable && !m_devices.isEmpty());
  m_microphone->setChecked(send);
  m_microphone->setEnabled(writable && (send || (tls && !target.isEmpty() && available)));
  if (!tls)
    note = tr("Enable TLS in settings");
  else if (target.isEmpty())
    note = tr("Choose one main computer");
  else if (!available)
    note = tr("Choose a connected input");
  else if (!send)
    note = tr("Also stays available on Mac");
  else if (!m_connected)
    note = tr("Waiting for connection");
  else if (m_microphoneState == "streaming")
    note = tr("Live");
  else if (m_microphoneState == "starting")
    note = tr("Starting microphone…");
  else if (m_microphoneState == "captureFailed")
    note = tr("Check input and permissions");
  else if (m_microphoneState == "playbackFailed")
    note = tr("Check VB-CABLE on PC");
  else
    note = tr("Waiting for receiver");
  m_microphone->setToolTip(tr("Share this input with %1 while keeping it available to Mac apps.")
                               .arg(Settings::value(Settings::Client::RemoteHost).toString()));
#else
  const bool trusted = tls && Settings::value(Settings::Security::CheckPeers).toBool();
  const bool receive = Settings::value(Settings::Server::ReceiveMicrophone).toBool();
  m_microphone->setChecked(receive);
  m_microphone->setEnabled(writable && (receive || trusted));
  if (!trusted)
    note = tr("Enable TLS and peer checks");
  else if (receive && m_microphoneState == "playbackFailed")
    note = tr("Check VB-CABLE installation");
  else if (receive && m_microphoneState == "streaming")
    note = tr("Live on VB-CABLE");
  else
    note = receive ? tr("Waiting for microphone") : tr("Requires VB-CABLE");
  m_microphone->setToolTip(
      tr("Route microphones from approved Macs to VB-CABLE. Select Seamline Microphone or CABLE Output as the input in "
         "your Windows app.")
  );
#endif
  m_microphone->setDetail(note);
}

void QuickPanel::refreshAudio(bool client, bool server, bool connected, bool busy, const QString &audioState)
{
  const bool mac = deskflow::platform::isMac();
  m_sendAudio->setVisible(client && mac);
  m_playAudio->setVisible(server && (mac || deskflow::platform::isWindows()));
  const bool tls = Settings::value(Settings::Security::TlsEnabled).toBool();
  const auto target = Settings::audioTarget();
  const bool send = !target.isEmpty() && Settings::value(Settings::Client::AudioTarget).toString() == target;
  const bool play = Settings::value(Settings::Server::PlayAudio).toBool();
  const bool supported =
      QOperatingSystemVersion::current() >= QOperatingSystemVersion(QOperatingSystemVersion::MacOS, 14, 2);
  const bool trusted = tls && Settings::value(Settings::Security::CheckPeers).toBool();
  m_audioControls->refresh(
      send && client && mac && supported, play && server && (mac || deskflow::platform::isWindows())
  );
  m_sendAudio->setChecked(send);
  m_playAudio->setChecked(play);
  m_sendAudio->setEnabled(Settings::isWritable() && !busy && (send || (supported && tls && !target.isEmpty())));
  m_playAudio->setEnabled(Settings::isWritable() && !busy && (play || trusted));
  m_playAudio->setDetail(trusted ? tr("From trusted devices") : tr("Enable TLS and peer checks"));
  m_playAudio->setToolTip(
      tr("Play audio from connected clients on your default output. Changing this restarts the connection.")
  );
  QString note;
  if (!supported)
    note = tr("Requires macOS 14.2 or later");
  else if (!tls)
    note = tr("Enable TLS in settings");
  else if (target.isEmpty())
    note = tr("Choose one main computer");
  else if (!send)
    note = tr("Play it on the other computer");
  else if (!connected)
    note = tr("Waiting for connection");
  else if (audioState == "streaming")
    note = tr("Streaming");
  else if (audioState == "starting")
    note = tr("Starting audio…");
  else if (audioState == "captureFailed")
    note = tr("Check audio permissions");
  else if (audioState == "mixerFailed")
    note = tr("App mixer unavailable");
  else if (audioState == "playbackFailed")
    note = tr("Check the other output");
  else
    note = tr("Waiting for playback");
  m_sendAudio->setDetail(note);
  m_sendAudio->setToolTip(
      note + "\n" +
      (audioState == "captureFailed"
           ? tr("Allow system audio recording in Privacy & Security and use 44.1 or 48 kHz stereo.")
           : tr("Play system audio only on the main computer. Changing this restarts the connection."))
  );
}

void QuickPanel::setFingerprintAvailable(bool available)
{
  m_security->setEnabled(available);
  m_security->setToolTip(available ? tr("View local fingerprint") : tr("No local certificate"));
}

void QuickPanel::setUpdate(const update::Machine &state)
{
  using enum update::Phase;
  const auto phase = state.phase();
  const bool busy = phase == Checking || phase == Downloading || phase == Installing || phase == Restarting;
  m_update->setBusy(busy);
  QString text;
  QString role;
  QString toolTip = tr("Check for updates");
  switch (phase) {
  case Idle:
    text = tr("Check now");
    break;
  case Checking:
    text = tr("Checking…");
    break;
  case UpToDate:
    text = tr("Up to date");
    toolTip = tr("Check again");
    break;
  case Available:
    text = tr("Install");
    role = QStringLiteral("action");
    toolTip = tr("Install and restart Seamline");
    break;
  case Downloading:
    text = tr("Downloading %1%").arg(state.percent());
    break;
  case Installing:
    text = tr("Installing…");
    break;
  case Restarting:
    text = tr("Restarting…");
    break;
  case Failed:
    text = tr("Try again");
    role = QStringLiteral("danger");
    toolTip = state.error();
    break;
  }
  if (phase == Available)
    toolTip = tr("Build %1 is ready").arg(state.release()->build.number) + QLatin1Char('\n') + toolTip;
  // the bar has room for a word or two, so the whole of a long label is in the tooltip
  m_update->setToolTip(busy ? text : toolTip);
  m_update->setLabel(text, role);
}
} // namespace deskflow::gui
