/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "QuickPanel.h"
#include "AudioControls.h"
#include "SeamView.h"
#include "Symbols.h"
#include "common/PlatformInfo.h"
#include "gui/Theme.h"
#include "gui/config/ServerConfig.h"
#include "gui/update/Updater.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHash>
#include <QIcon>
#include <QLabel>
#include <QOperatingSystemVersion>
#include <QPainter>
#include <QPushButton>
#include <QShowEvent>
#include <QStyle>
#include <QStyleHints>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace deskflow::gui {
namespace {

constexpr int kDetailWidth = 240;
//! Where the text of a row starts, which the controls below it line up with
constexpr int kTextInset = 46;

QPixmap switchPixmap(bool on, bool enabled)
{
  constexpr qreal kRatio = 3;
  QPixmap pixmap(QSize(38, 22) * kRatio);
  pixmap.setDevicePixelRatio(kRatio);
  pixmap.fill(Qt::transparent);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(Qt::NoPen);
  painter.setOpacity(enabled ? 1 : .5);
  painter.setBrush(theme::color(on ? "@primary" : "@control"));
  painter.drawRoundedRect(QRectF(0, 0, 38, 22), 11, 11);
  painter.setBrush(Qt::white);
  painter.drawEllipse(QRectF(on ? 18 : 2, 2, 18, 18));
  return pixmap;
}

//! What holds the cursor, in words: the app without its path or ".exe"
QString lockDetail(const QString &reason)
{
  if (reason == QStringLiteral("manual"))
    return QuickPanel::tr("Locked by you");
  const auto app = reason.startsWith(QStringLiteral("game: ")) ? reason.mid(6) : reason;
  return app.isEmpty() ? QuickPanel::tr("Staying on this computer")
                       : QuickPanel::tr("Held by %1").arg(QuickPanel::appName(app));
}

QString thisComputer()
{
  return deskflow::platform::isMac()       ? QuickPanel::tr("This Mac")
         : deskflow::platform::isWindows() ? QuickPanel::tr("This PC")
                                           : QuickPanel::tr("This computer");
}

} // namespace

//! A rounded group that draws a hairline above each row but its first
class PanelCard final : public QWidget
{
public:
  using QWidget::QWidget;

protected:
  void paintEvent(QPaintEvent *) override
  {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(theme::color("@card"));
    painter.drawRoundedRect(rect(), 13, 13);
    int first = height();
    const auto rows = findChildren<QPushButton *>(Qt::FindDirectChildrenOnly);
    for (const auto *row : rows)
      if (row->isVisible())
        first = std::min(first, row->y());
    for (const auto *row : rows)
      if (row->isVisible() && row->y() > first)
        painter.fillRect(QRect(kTextInset, row->y(), width() - kTextInset, 1), theme::color("@line"));
  }
};

class PanelRow final : public QPushButton
{
public:
  PanelRow(Symbol icon, const QString &title, QWidget *parent)
      : QPushButton(parent),
        m_icon(icon),
        m_image{new QLabel(this)},
        m_note{new QLabel(this)},
        m_value{new QLabel(this)},
        m_arrow{new QLabel(this)}
  {
    setObjectName("panelRow");
    setProperty("role", "row");
    setAccessibleName(title);
    setFlat(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_note->setObjectName("rowNote");
    m_note->setTextFormat(Qt::PlainText);
    m_note->hide();
    m_value->setObjectName("rowValue");
    m_value->setTextFormat(Qt::PlainText);

    auto *text = new QVBoxLayout;
    text->setSpacing(1);
    text->addStretch();
    text->addWidget(new QLabel(title, this));
    text->addWidget(m_note);
    text->addStretch();
    auto *box = new QHBoxLayout(this);
    box->setContentsMargins(13, 6, 13, 6);
    box->setSpacing(12);
    box->addWidget(m_image);
    box->addLayout(text, 1);
    box->addWidget(m_value, 0, Qt::AlignRight | Qt::AlignVCenter);
    box->addWidget(m_arrow);

    if (icon == Symbol::Clipboard || icon == Symbol::Audio || icon == Symbol::Microphone) {
      setCheckable(true);
      setChecked(icon == Symbol::Clipboard);
      m_arrow->hide();
      connect(this, &QPushButton::toggled, this, &PanelRow::refreshIcon);
    }
    for (auto *child : findChildren<QLabel *>())
      child->setAttribute(Qt::WA_TransparentForMouseEvents);
  }

  void refreshIcon()
  {
    const bool on = isCheckable() && isChecked() && isEnabled();
    m_image->setPixmap(symbolPixmap(m_icon, 20, on ? "@accent" : "@muted"));
    m_arrow->setPixmap(symbolPixmap(Symbol::Chevron, 12, "@muted"));
    if (isCheckable())
      m_value->setPixmap(switchPixmap(isChecked(), isEnabled()));
  }

  QSize sizeHint() const override
  {
    return layout()->sizeHint().expandedTo(QSize(0, m_note->isHidden() ? 44 : 54));
  }

  //! \p role is "action" for a value that asks for a click, "warning" or "danger" to draw the eye
  void setValue(const QString &value, const QString &role = {})
  {
    m_value->setText(value);
    theme::setRole(m_value, role);
    m_value->updateGeometry();
    setAccessibleDescription(value);
  }

  //! A second line under the title, gone when \p note is empty
  void setNote(const QString &note)
  {
    m_note->setText(m_note->fontMetrics().elidedText(note, Qt::ElideRight, 190));
    m_note->setVisible(!note.isEmpty());
    updateGeometry();
  }

  //! A busy row keeps its look but takes no clicks
  void setBusy(bool busy)
  {
    setAttribute(Qt::WA_TransparentForMouseEvents, busy);
    setFocusPolicy(busy ? Qt::NoFocus : Qt::StrongFocus);
  }

  //! Only a row that opens something points at it
  void setOpens(bool opens)
  {
    m_arrow->setVisible(opens);
  }

protected:
  void changeEvent(QEvent *event) override
  {
    QPushButton::changeEvent(event);
    if (event->type() == QEvent::EnabledChange) {
      setCursor(isEnabled() ? Qt::PointingHandCursor : Qt::ArrowCursor);
      refreshIcon();
    }
  }

private:
  Symbol m_icon;
  QLabel *m_image;
  QLabel *m_note;
  QLabel *m_value;
  QLabel *m_arrow;
};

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
   #quickPanel QLabel { font-size:14px; font-weight:500; }
   #quickPanel QLabel#status { font-family:"Seamline Display"; font-size:25px; font-weight:400; }
   #quickPanel QLabel#detail { font-size:13px; font-weight:400; color:@muted; }
   #quickPanel QPushButton[role="row"] {
     padding:0; margin:3px; border:1px solid transparent; border-radius:10px; background:transparent;
   }
   #quickPanel QPushButton[role="row"]:hover { background:@hover; }
   #quickPanel QPushButton[role="row"]:focus { border-color:@accent; }
   #quickPanel QComboBox { background:@tint; border-color:transparent; font-size:13px; }
   #quickPanel QComboBox:hover { border-color:@field; }
   #quickPanel QComboBox:focus { border-color:@accent; }
   #quickPanel QPushButton#appMixer { background:@tint; padding:4px 10px; font-size:12px; }
   #quickPanel QPushButton#appMixer:hover { border-color:@field; }
   #quickPanel QPushButton#footer { color:@muted; font-size:12px; padding:5px 7px; }
   #quickPanel QPushButton#footer:hover { color:@ink; }
   #quickPanel QPushButton#footer:disabled { color:@disabled; }
   #quickPanel QPushButton#toggle { color:@ink; font-weight:600; padding:8px 18px; border-radius:10px; border-color:transparent; }
   #quickPanel QPushButton#toggle:focus { border-color:@accent; }
   #quickPanel QPushButton#toggle:disabled { color:@disabled; }
   #quickPanel QPushButton#toggle[role="start"] { color:white; background:@primary; }
   #quickPanel QPushButton#toggle[role="start"]:hover { background:@pressed; }
   #quickPanel QLabel#rowNote { color:@muted; font-size:12px; font-weight:400; }
   #quickPanel QLabel#rowValue { color:@muted; font-size:13px; font-weight:400; }
   #quickPanel QLabel#rowValue[role="action"] { color:white; background:@primary; border-radius:8px; padding:5px 12px; font-weight:600; }
   #quickPanel QLabel#rowValue[role="warning"] { color:@warning; font-weight:500; }
   #quickPanel QLabel#rowValue[role="danger"] { color:@danger; font-weight:500; }
  )")));
  m_settings->setIcon(QIcon(symbolPixmap(Symbol::Gear, 16, "@muted")));
  m_security->setIcon(QIcon(symbolPixmap(Symbol::Shield, 16, "@muted")));
  m_logs->setIcon(QIcon(symbolPixmap(Symbol::Logs, 16, "@muted")));
  for (auto *row : {m_game, m_layout, m_clipboard, m_sendAudio, m_playAudio, m_microphone, m_setup, m_update})
    row->refreshIcon();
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
  body->setContentsMargins(16, 6, 16, 10);
  body->setSpacing(12);
  m_seam = new SeamView(this);
  body->addWidget(m_seam);
  auto *summary = new QHBoxLayout;
  summary->setSpacing(10);
  auto *labels = new QVBoxLayout;
  labels->setSpacing(1);
  m_status = new QLabel(this);
  m_status->setObjectName("status");
  m_detail = new QLabel(this);
  m_detail->setObjectName("detail");
  m_detail->setTextFormat(Qt::PlainText);
  m_detail->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  labels->addWidget(m_status);
  labels->addWidget(m_detail);
  summary->addLayout(labels, 1);
  m_toggle = new QPushButton(this);
  m_toggle->setObjectName("toggle");
  summary->addWidget(m_toggle);
  summary->setContentsMargins(3, 2, 0, 4);
  body->addLayout(summary);
  connect(m_toggle, &QPushButton::clicked, this, &QuickPanel::toggleSharing);
  auto card = [&] {
    auto *box = new PanelCard(this);
    auto *rows = new QVBoxLayout(box);
    rows->setSpacing(0);
    rows->setContentsMargins(0, 0, 0, 0);
    body->addWidget(box);
    return rows;
  };
  auto *rows = card();
  m_sharing = rows->parentWidget();
  m_game = new PanelRow(Symbol::Game, tr("Game Lock"), this);
  m_layout = new PanelRow(Symbol::Display, tr("Display layout"), this);
  m_layout->setObjectName("displayLayout");
  m_clipboard = new PanelRow(Symbol::Clipboard, tr("Share clipboard"), this);
  m_clipboard->setObjectName("clipboard");
  m_sendAudio = new PanelRow(Symbol::Audio, tr("Send system audio"), this);
  m_playAudio = new PanelRow(Symbol::Audio, tr("Play client audio"), this);
  for (auto *row : {m_sendAudio, m_playAudio})
    connect(row, &QPushButton::clicked, this, &QuickPanel::audioChanged);
  m_setup = new PanelRow(Symbol::Setup, tr("Connection"), this);
  for (auto *row : {m_game, m_layout, m_clipboard, m_sendAudio, m_playAudio})
    rows->addWidget(row);
  m_audioControls = new AudioControls(this);
  rows->addWidget(m_audioControls);
  m_microphone = new PanelRow(
      Symbol::Microphone, deskflow::platform::isWindows() ? tr("Receive microphone") : tr("Share microphone"), this
  );
  m_microphone->setObjectName("microphone");
  rows->addWidget(m_microphone);
  m_input = new QComboBox(this);
  m_input->setObjectName("microphoneDevice");
  m_input->setAccessibleName(tr("Microphone input"));
  m_input->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
  m_inputRow = new QWidget(this);
  auto *inputRow = new QHBoxLayout(m_inputRow);
  inputRow->setContentsMargins(kTextInset, 0, 14, 13);
  inputRow->addWidget(m_input);
  rows->addWidget(m_inputRow);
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
  connect(m_setup, &QPushButton::clicked, this, &QuickPanel::setupRequested);
  m_update = new PanelRow(Symbol::Update, tr("Software update"), this);
  auto *system = card();
  system->addWidget(m_setup);
  system->addWidget(m_update);
  m_update->setVisible(update::Updater::supported());
  m_update->setOpens(false);
  connect(m_update, &QPushButton::clicked, this, &QuickPanel::updateRequested);
  // spare height goes here, never into the rows
  body->addStretch(1);
  auto *footer = new QHBoxLayout;
  const auto footerButton = [this](const QString &text) {
    auto *button = new QPushButton(text, this);
    button->setObjectName("footer");
    button->setFlat(true);
    return button;
  };
  m_security = footerButton(tr("Security"));
  connect(m_security, &QPushButton::clicked, this, &QuickPanel::fingerprintRequested);
  footer->addWidget(m_security);
  footer->addStretch();
  m_logs = footerButton(tr("Logs"));
  m_logs->setToolTip(tr("Show or hide the log"));
  connect(m_logs, &QPushButton::clicked, this, &QuickPanel::logsRequested);
  footer->addWidget(m_logs);
  m_settings = footerButton(tr("Settings"));
  m_settings->setAccessibleName(tr("Preferences"));
  m_settings->setToolTip(tr("Preferences"));
  connect(m_settings, &QPushButton::clicked, this, &QuickPanel::settingsRequested);
  footer->addWidget(m_settings);
  refreshAppearance();
  connect(
      qApp->styleHints(), &QStyleHints::colorSchemeChanged, this, &QuickPanel::refreshAppearance, Qt::QueuedConnection
  );
  body->addLayout(footer);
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
  else if (connected)
    status = locked ? tr("Cursor locked") : tr("Connected");
  else if (server)
    status = tr("Waiting for devices");
  else
    status = tr("Connecting…");
  m_status->setText(status);
  m_toggle->setEnabled(process != Stopping && process != Starting);
  m_toggle->setText(!configured ? tr("Set up") : running ? tr("Pause") : server ? tr("Start") : tr("Connect"));
  theme::setRole(m_toggle, running ? QString() : QStringLiteral("start"));
  const auto host = Settings::value(Settings::Client::RemoteHost).toString();
  QString detail;
  if (!configured)
    detail = tr("Choose which keyboard to use");
  else if (client)
    detail = connected ? tr("Cross the screen edge to switch")
             : running ? tr("Looking for %1").arg(host)
                       : tr("Nothing is shared right now");
  else if (locked)
    detail = lockDetail(lock.reason);
  else if (!clients.isEmpty())
    detail = tr("Cross the screen edge to switch");
  else if (running)
    detail = tr("Open Seamline on the other computer");
  else
    detail = tr("Nothing is shared right now");
  m_detail->setText(m_detail->fontMetrics().elidedText(detail, Qt::ElideMiddle, kDetailWidth));
  m_detail->setToolTip(detail);
  refreshSeam(mode, configured, running, connected, locked, clients);
  if (server) {
    const auto count = std::ranges::count_if(config.computers(), [](const auto &pc) { return !pc.isNull(); });
    m_layout->setValue(external ? tr("External file") : count == 1 ? tr("1 display") : tr("%1 displays").arg(count));
  }
  m_sharing->setVisible(server || (client && deskflow::platform::isMac()));
  m_setup->setValue(server ? tr("Sharing") : client ? tr("Receiving") : tr("Not set up"));
  m_game->setVisible(server && deskflow::platform::isWindows());
  m_game->setValue(locked ? tr("Locked") : tr("Automatic"), locked ? QStringLiteral("warning") : QString());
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
  m_security->setText(
      !connected                                                 ? tr("Security")
      : secure                                                   ? tr("Encrypted")
      : Settings::value(Settings::Security::TlsEnabled).toBool() ? tr("TLS enabled")
                                                                 : tr("Unencrypted")
  );
}

void QuickPanel::refreshSeam(
    Settings::CoreMode mode, bool configured, bool running, bool connected, bool locked, const QStringList &clients
)
{
  using State = SeamView::State;
  SeamView::Side here{Symbol::Display, thisComputer(), tr("Not set up")};
  SeamView::Side there{Symbol::Display, tr("Other computer"), tr("Not connected")};
  QString summary = tr("Not set up");
  if (configured && mode == Settings::CoreMode::Client) {
    const auto host = Settings::value(Settings::Client::RemoteHost).toString();
    here.note = tr("Receiving");
    there = {Symbol::Keyboard, host, tr("Keyboard and mouse")};
    summary = connected ? tr("Receiving from %1").arg(host) : tr("Not connected to %1").arg(host);
  } else if (configured) {
    here.symbol = Symbol::Keyboard;
    here.note = tr("Keyboard and mouse");
    if (connected) {
      there.name = clients.size() == 1 ? clients.first() : tr("%1 computers").arg(clients.size());
      there.note = tr("Receiving");
    }
    summary = connected ? tr("Sharing with %1").arg(clients.join(", ")) : tr("Not connected");
  }
  m_seam->setSides(
      here, there,
      !connected ? (running ? State::Reaching : State::Apart)
      : locked   ? State::Held
                 : State::Joined
  );
  m_seam->setAccessibleName(summary);
  m_seam->setToolTip(summary);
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
  m_microphone->setNote(note);
  m_microphone->setAccessibleDescription(note);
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
  m_playAudio->setNote(trusted ? tr("From trusted devices") : tr("Enable TLS and peer checks"));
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
  m_sendAudio->setNote(note);
  m_sendAudio->setAccessibleDescription(note);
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
  m_update->setToolTip(busy ? QString() : toolTip);
  m_update->setNote(
      phase == Available ? tr("Build %1 is ready").arg(state.release()->build.number)
      : phase == Failed  ? state.error().section(QStringLiteral(": "), 0, 0)
                         : QString()
  );
  m_update->setValue(text, role);
}
} // namespace deskflow::gui
