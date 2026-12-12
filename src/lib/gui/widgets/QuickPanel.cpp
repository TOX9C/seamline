/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "QuickPanel.h"
#include "common/PlatformInfo.h"
#include "gui/StyleUtils.h"
#ifdef Q_OS_MACOS
#include "gui/OSXHelpers.h"
#endif
#include "gui/config/ServerConfig.h"
#include "gui/update/Updater.h"

#include <QDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>

#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace deskflow::gui {
namespace {
enum class Symbol
{
  Brand,
  Game,
  Display,
  Clipboard,
  Setup,
  Update,
  Shield,
  Gear
};

bool darkMode()
{
  const auto choice = Settings::value(Settings::Gui::Appearance).toString();
  if (choice == "light" || choice == "dark")
    return choice == "dark";
  const auto scheme = QGuiApplication::styleHints()->colorScheme();
  return scheme == Qt::ColorScheme::Unknown ? isDarkMode() : scheme == Qt::ColorScheme::Dark;
}

QString themed(QString css)
{
  const bool dark = darkMode();
  return css.replace("@window", dark ? "#202124" : "#f4f5f7")
      .replace("@card", dark ? "#2c2e32" : "#ffffff")
      .replace("@line", dark ? "#41444a" : "#dde1e8")
      .replace("@ink", dark ? "#f2f3f5" : "#1c212a")
      .replace("@muted", dark ? "#adb3bf" : "#596476")
      .replace("@accent", dark ? "#8ebaff" : "#1559b9")
      .replace("@hover", dark ? "#373f4c" : "#e6eefb")
      .replace("@disabled", dark ? "#858994" : "#737f91");
}

QPixmap symbol(Symbol kind)
{
  QPixmap pix(96, 96);
  pix.setDevicePixelRatio(3);
  pix.fill(Qt::transparent);
  QPainter p(&pix);
  p.setRenderHint(QPainter::Antialiasing);
  if (kind != Symbol::Brand && kind != Symbol::Shield && kind != Symbol::Gear) {
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(darkMode() ? "#323f54" : "#eaf2ff"));
    p.drawRoundedRect(QRectF(0, 0, 32, 32), 9, 9);
    p.translate(6, 6);
    p.scale(.84, .84);
  } else {
    p.scale(1.33, 1.33);
  }
  p.setPen(QPen(
      QColor(themed(kind == Symbol::Gear || kind == Symbol::Shield ? "@muted" : "@accent")), 1.8, Qt::SolidLine,
      Qt::RoundCap, Qt::RoundJoin
  ));
  p.setBrush(Qt::NoBrush);
  QPainterPath path;
  switch (kind) {
  case Symbol::Brand:
    p.setPen(QPen(QColor(themed("@accent")), 3.6, Qt::SolidLine, Qt::RoundCap));
    path.moveTo(3, 15);
    path.lineTo(13, 5);
    path.quadTo(17, 1, 20, 5);
    path.moveTo(4, 19);
    path.quadTo(7, 23, 11, 19);
    path.lineTo(21, 9);
    p.drawPath(path);
    p.setOpacity(.55);
    p.drawLine(3, 8, 7, 4);
    p.drawLine(17, 20, 21, 16);
    break;
  case Symbol::Display:
    p.drawRoundedRect(QRectF(2, 3, 20, 14), 2, 2);
    p.drawLine(12, 17, 12, 21);
    p.drawLine(8, 21, 16, 21);
    break;
  case Symbol::Clipboard:
    p.drawRoundedRect(QRectF(8, 7, 12, 14), 2, 2);
    path.moveTo(5, 17);
    path.quadTo(3, 17, 3, 15);
    path.lineTo(3, 4);
    path.quadTo(3, 2, 5, 2);
    path.lineTo(13, 2);
    path.quadTo(15, 2, 15, 4);
    p.drawPath(path);
    break;
  case Symbol::Game:
    path.moveTo(8, 6);
    path.lineTo(16, 6);
    path.cubicTo(22, 6, 24, 24, 18, 18);
    path.lineTo(15, 15);
    path.lineTo(9, 15);
    path.lineTo(6, 18);
    path.cubicTo(0, 24, 2, 6, 8, 6);
    p.drawPath(path);
    p.drawLine(6, 11, 10, 11);
    p.drawLine(8, 9, 8, 13);
    p.drawPoint(15, 12);
    p.drawPoint(18, 10);
    break;
  case Symbol::Shield:
    path.moveTo(12, 2);
    path.lineTo(20, 5);
    path.quadTo(22, 17, 12, 22);
    path.quadTo(2, 17, 4, 5);
    path.closeSubpath();
    p.drawPath(path);
    p.drawLine(9, 12, 11, 14);
    p.drawLine(11, 14, 15, 10);
    break;
  case Symbol::Update:
    p.drawArc(QRectF(4, 4, 16, 16), 18 * 16, 300 * 16);
    p.drawLine(20, 4, 20, 10);
    p.drawLine(14, 10, 20, 10);
    break;
  case Symbol::Setup:
    for (int y : {7, 17}) {
      const int x = y == 7 ? 8 : 16;
      p.drawLine(2, y, x - 3, y);
      p.drawLine(x + 3, y, 22, y);
      p.drawEllipse(QPoint(x, y), 3, 3);
    }
    break;
  case Symbol::Gear:
    p.translate(12, 12);
    p.drawEllipse(QPoint(0, 0), 3, 3);
    for (int i = 0; i < 8; ++i) {
      p.drawLine(-2, -10, 2, -10);
      p.drawLine(2, -10, 3, -8);
      p.drawLine(-2, -10, -3, -8);
      p.drawLine(3, -8, 4, -8);
      p.rotate(45);
    }
    break;
  }
  return pix;
}

} // namespace

class PanelRow final : public QPushButton
{
public:
  PanelRow(Symbol icon, const QString &title, QWidget *parent) : QPushButton(parent), m_icon(icon)
  {
    setObjectName("panelRow");
    setAccessibleName(title);
    setFlat(true);
    setMinimumHeight(53);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setCursor(Qt::PointingHandCursor);
    auto *box = new QHBoxLayout(this);
    box->setContentsMargins(10, 5, 13, 5);
    box->setSpacing(10);
    m_image = new QLabel(this);
    box->addWidget(m_image);
    box->addWidget(new QLabel(title, this));
    box->addStretch();
    m_value = new QLabel(this);
    m_value->setObjectName("rowValue");
    m_value->setTextFormat(Qt::PlainText);
    box->addWidget(m_value);
    auto *arrow = new QLabel(QStringLiteral("›"), this);
    arrow->setObjectName("chevron");
    if (icon == Symbol::Clipboard) {
      setCheckable(true);
      arrow->hide();
      connect(this, &QPushButton::toggled, this, [this](bool enabled) {
        QPixmap pix(108, 60);
        pix.setDevicePixelRatio(3);
        pix.fill(Qt::transparent);
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(enabled ? "#2674ed" : "#a0aec5"));
        p.drawRoundedRect(QRectF(0, 0, 36, 20), 10, 10);
        p.setBrush(Qt::white);
        p.drawEllipse(QRectF(enabled ? 19 : 3, 3, 14, 14));
        p.end();
        m_value->setPixmap(pix);
      });
      setChecked(true);
    }
    box->addWidget(arrow);
    for (auto *child : findChildren<QLabel *>())
      child->setAttribute(Qt::WA_TransparentForMouseEvents);
  }
  void refreshIcon()
  {
    m_image->setPixmap(symbol(m_icon));
  }
  QSize sizeHint() const override
  {
    return layout()->sizeHint().expandedTo(QSize(0, 53));
  }
  void setValue(const QString &value)
  {
    m_value->setText(value);
    m_value->setMinimumWidth(m_value->fontMetrics().horizontalAdvance(value) + 3);
    layout()->invalidate();
    setAccessibleDescription(value);
  }

private:
  Symbol m_icon;
  QLabel *m_image;
  QLabel *m_value;
};

QPixmap QuickPanel::screens(int count, int primary, int laptop, bool locked)
{
  QPixmap pix(1008, 270);
  pix.setDevicePixelRatio(3);
  pix.fill(Qt::transparent);
  QPainter p(&pix);
  p.setRenderHint(QPainter::Antialiasing);
  count = std::clamp(count, 1, 5);
  const qreal gap = count > 3 ? 16 : 25;
  const qreal w = std::min(106., (328. - gap * (count - 1)) / count);
  const qreal start = (336. - count * w - gap * (count - 1)) * .5;
  for (int i = 0; i < count; ++i) {
    const bool main = i == primary;
    const bool portable = i == laptop;
    const qreal width = w * (main ? 1. : .87);
    const qreal h = width * (portable ? .64 : .56);
    const qreal x = start + i * (w + gap) + (w - width) * .5;
    const qreal y = 76 - h - (portable ? 4 : 11);
    const QRectF bezel(x, y, width, h);
    p.setPen(Qt::NoPen);
    QLinearGradient metal(x, 0, x + width, 0);
    metal.setColorAt(0, QColor("#657287"));
    metal.setColorAt(.48, QColor("#c9d1e1"));
    metal.setColorAt(1, QColor("#596276"));
    p.setBrush(metal);
    if (portable)
      p.drawRoundedRect(QRectF(x - 4, 72, width + 8, 4), 2, 2);
    else {
      p.drawRect(QRectF(x + width * .43, 64, width * .14, 10));
      p.drawRoundedRect(QRectF(x + width * .29, 73, width * .42, 3), 1.5, 1.5);
    }
    if (main) {
      p.setBrush(QColor(locked ? "#d58a14" : "#3279f2"));
      p.drawRoundedRect(bezel.adjusted(-2, -2, 2, 2), 6, 6);
    }
    p.setBrush(QColor("#121a2a"));
    p.drawRoundedRect(bezel, 4, 4);
    p.save();
    QPainterPath display;
    display.addRoundedRect(bezel.adjusted(2, 2, -2, -2), 2, 2);
    p.setClipPath(display);
    QLinearGradient sky(0, y, 0, y + h);
    sky.setColorAt(0, QColor("#304db2"));
    sky.setColorAt(.54, QColor("#62b5ff"));
    sky.setColorAt(1, QColor("#d9faff"));
    p.fillRect(bezel, sky);
    if (main) {
      p.setBrush(QColor("#fff6d8"));
      p.drawEllipse(QPointF(x + width * .63, y + h * .48), h * .12, h * .12);
    }
    const QColor layers[] = {QColor("#6298ef"), QColor("#3765d4"), QColor("#2349b3"), QColor("#173280")};
    for (int k = 0; k < 4; k++) {
      QPainterPath ridge;
      ridge.moveTo(x, y + h);
      for (int j = 0; j <= 100; j++) {
        const auto t = (j + i * 100) * .06;
        const auto depth =
            .54 + .115 * k + .105 * std::sin(t + k) + .05 * std::cos(t * 2.4 + k) + .02 * std::sin(t * 26);
        ridge.lineTo(x + width * j / 100, y + h * depth);
      }
      ridge.lineTo(x + width, y + h);
      p.fillPath(ridge, layers[k]);
    }
    if (main) {
      p.translate(x + width * .5, y + h * .52);
      p.setPen(QPen(QColor("#142750"), 1));
      p.setBrush(Qt::white);
      if (locked) {
        p.setPen(QPen(QColor("#ffe49e"), 2));
        p.drawArc(QRectF(-4, -9, 8, 12), 0, 180 * 16);
        p.setBrush(QColor("#ffd277"));
        p.drawRoundedRect(QRectF(-6, -3, 12, 10), 2, 2);
      } else {
        p.drawPolygon(QPolygonF{{0, 0}, {12, 8}, {7, 9}, {10, 15}, {7, 16}, {4, 10}, {0, 13}});
      }
    }
    p.restore();
    if (i + 1 < count) {
      p.setPen(QPen(QColor("#607393"), 1.5, Qt::SolidLine, Qt::RoundCap));
      const auto cx = start + i * (w + gap) + w + gap / 2;
      p.drawLine(QLineF(cx - 6, 45, cx + 6, 45));
      for (int d : {-1, 1})
        for (int a : {-1, 1})
          p.drawLine(QLineF(cx + d * 6, 45, cx + d * 3, 45 + a * 3));
    }
  }
  return pix;
}

void QuickPanel::applyAppearance()
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
  const auto choice = Settings::value(Settings::Gui::Appearance).toString();
  QGuiApplication::styleHints()->setColorScheme(
      choice == "dark"    ? Qt::ColorScheme::Dark
      : choice == "light" ? Qt::ColorScheme::Light
                          : Qt::ColorScheme::Unknown
  );
#endif
}

void QuickPanel::styleDialog(QDialog *dialog)
{
  dialog->setStyleSheet(themed(QStringLiteral(R"(
 QDialog {background:@window;color:@ink;}
 QLabel, QRadioButton, QCheckBox, QGroupBox { color:@ink;font-size:13px; }
 QLabel#heading { font-size:21px; font-weight:600; }
 QLabel#pauseTip, QLabel#serverTip {color:@muted;}
 QDialog#quickDialog QRadioButton { spacing:9px;padding:7px 9px;background:@card;border-radius:8px;border:1px solid @line; }
 QDialog#quickDialog QRadioButton:checked {background:@hover;border-color:@accent;}
 QPushButton { background:@card; color:@accent; padding:7px 12px; border:1px solid @line; border-radius:8px; font-weight:500; }
 QPushButton:hover, QPushButton:focus { background:@hover; border-color:@accent; }
 QPushButton:disabled, QRadioButton:disabled, QCheckBox:disabled, QLabel:disabled { color:@disabled; }
 QPushButton:default:enabled { color:white; background:#2265cc; border-color:#2265cc; }
 QComboBox, QLineEdit, QPlainTextEdit, QSpinBox {color:@ink;background:@card;border:1px solid @line;border-radius:7px;padding:6px 9px;}
 QComboBox {min-width:105px;}
 QLineEdit:focus, QComboBox:focus {border-color:@accent;}
 QComboBox QAbstractItemView {color:@ink;background:@card; selection-background-color:#2265cc;selection-color:white;}
 QComboBox QLineEdit { border:none;padding:0; }
 QWidget#rules, QTabWidget::pane {background:@card;border-radius:10px;}
 QTabBar::tab {color:@muted;background:@window;padding:7px 10px;}
 QTabBar::tab:selected {color:@accent;background:@card;border-radius:7px;}
 )")));
#ifdef Q_OS_MACOS
  blendTitleBar(dialog, darkMode());
#endif
}

void QuickPanel::refreshAppearance()
{
  setStyleSheet(themed(QStringLiteral(R"(
   #quickPanel { background:@window; }
   #quickPanel QLabel, #quickPanel QPushButton { color:@ink; font-size:14px; font-weight:500; background:transparent; border:0; }
   #quickPanel QLabel#brand { font-size:16px;font-weight:600; }
   #quickPanel QLabel#status { font-size:24px;font-weight:650; }
   #quickPanel QLabel#detail { font-size:13px; color:@muted;font-weight:400; }
   #quickPanel QWidget#card { background:@card;border-radius:13px; }
   #quickPanel QPushButton { border-radius:9px; padding:5px; font-size:12px;color:@muted; }
   #quickPanel QPushButton#panelRow, #quickPanel QPushButton#clipboard, #quickPanel QPushButton#displayLayout {padding:0;}
   #quickPanel QPushButton#toggle { color:@accent; background:@card; font-weight:600; padding:8px 14px; font-size:13px; }
   #quickPanel QPushButton:hover, #quickPanel QPushButton#toggle:hover {background:@hover;}
   #quickPanel QPushButton:focus {border:1px solid @accent;}
   #quickPanel QLabel#rowValue { color:@accent; font-size:12px; font-weight:500; }
   #quickPanel QLabel#chevron {color:@muted; font-size:20px; font-weight:400;}
   #quickPanel QPushButton:disabled {color:@disabled;}
  )")));
  m_logo->setPixmap(symbol(Symbol::Brand).scaled(72, 72, Qt::KeepAspectRatio, Qt::SmoothTransformation));
  m_settings->setIcon(QIcon(symbol(Symbol::Gear)));
  m_security->setIcon(QIcon(symbol(Symbol::Shield)));
  for (auto *row : {m_game, m_layout, m_clipboard, m_setup, m_update})
    row->refreshIcon();
#ifdef Q_OS_MACOS
  blendTitleBar(window(), darkMode());
#endif
}

QuickPanel::QuickPanel(QWidget *parent) : QWidget(parent)
{
  setObjectName("quickPanel");
  setAttribute(Qt::WA_StyledBackground);
  setMinimumWidth(380);
  auto *body = new QVBoxLayout(this);
  body->setContentsMargins(18, 14, 18, 12);
  body->setSpacing(10);
  auto *header = new QHBoxLayout;
  m_logo = new QLabel(this);
  header->addWidget(m_logo);
  auto *brand = new QLabel(QStringLiteral("Seamline"), this);
  brand->setObjectName("brand");
  header->addWidget(brand);
  header->addStretch();
  m_settings = new QPushButton(this);
  m_settings->setIconSize({20, 20});
  m_settings->setAccessibleName(tr("Preferences"));
  m_settings->setToolTip(tr("Preferences"));
  connect(m_settings, &QPushButton::clicked, this, &QuickPanel::settingsRequested);
  header->addWidget(m_settings);
  body->addLayout(header);
  body->addSpacing(5);
  auto *summary = new QHBoxLayout;
  auto *labels = new QVBoxLayout;
  labels->setSpacing(5);
  m_status = new QLabel(this);
  m_status->setObjectName("status");
  m_detail = new QLabel(this);
  m_detail->setObjectName("detail");
  m_detail->setTextFormat(Qt::PlainText);
  m_detail->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  auto *headline = new QHBoxLayout;
  headline->setSpacing(8);
  m_indicator = new QLabel(this);
  m_indicator->setFixedSize(10, 10);
  headline->addWidget(m_indicator);
  headline->addWidget(m_status, 1);
  labels->addLayout(headline);
  labels->addWidget(m_detail);
  summary->addLayout(labels, 1);
  m_toggle = new QPushButton(this);
  m_toggle->setObjectName("toggle");
  summary->addWidget(m_toggle);
  summary->setContentsMargins(5, 0, 4, 5);
  body->addLayout(summary);
  connect(m_toggle, &QPushButton::clicked, this, &QuickPanel::toggleSharing);
  auto card = [&] {
    auto *box = new QWidget(this);
    box->setObjectName("card");
    auto *rows = new QVBoxLayout(box);
    rows->setSpacing(0);
    rows->setContentsMargins(3, 3, 3, 3);
    body->addWidget(box);
    return rows;
  };
  auto *rows = card();
  m_game = new PanelRow(Symbol::Game, tr("Game Lock"), this);
  m_layout = new PanelRow(Symbol::Display, tr("Display layout"), this);
  m_layout->setObjectName("displayLayout");
  m_clipboard = new PanelRow(Symbol::Clipboard, tr("Share clipboard"), this);
  m_clipboard->setObjectName("clipboard");
  m_setup = new PanelRow(Symbol::Setup, tr("Connection setup"), this);
  for (auto *row : {m_game, m_layout, m_clipboard, m_setup})
    rows->addWidget(row);
  connect(m_game, &QPushButton::clicked, this, &QuickPanel::gameRequested);
  connect(m_layout, &QPushButton::clicked, this, &QuickPanel::layoutRequested);
  connect(m_clipboard, &QPushButton::clicked, this, &QuickPanel::clipboardChanged);
  connect(m_setup, &QPushButton::clicked, this, &QuickPanel::setupRequested);
  m_update = new PanelRow(Symbol::Update, tr("Software update"), this);
  auto *updates = card();
  updates->addWidget(m_update);
  updates->parentWidget()->setVisible(update::Updater::supported());
  connect(m_update, &QPushButton::clicked, this, &QuickPanel::updateRequested);
  auto *footer = new QHBoxLayout;
  m_security = new QPushButton(tr("Security"), this);
  connect(m_security, &QPushButton::clicked, this, &QuickPanel::fingerprintRequested);
  footer->addWidget(m_security);
  footer->addStretch();
  auto *logs = new QPushButton(tr("Logs"), this);
  connect(logs, &QPushButton::clicked, this, &QuickPanel::logsRequested);
  footer->addWidget(logs);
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
    const QStringList &clients, const CursorLockStatus &lock, bool secure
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
    status = tr("Connected");
  else if (server)
    status = tr("Waiting for devices");
  else
    status = tr("Connecting…");
  m_status->setText(status);
  m_toggle->setEnabled(process != Stopping && process != Starting);
  m_toggle->setText(!configured ? tr("Set up") : running ? tr("Pause") : server ? tr("Start") : tr("Connect"));
  m_indicator->setStyleSheet(QStringLiteral("QLabel {border-radius:5px; background:%1;}")
                                 .arg(
                                     connected ? "#32bd83"
                                     : running ? "#e3a44a"
                                               : "#8993a1"
                                 ));
  const auto host = Settings::value(Settings::Client::RemoteHost).toString();
  QString detail;
  if (!configured)
    detail = tr("Choose which keyboard to use");
  else if (client)
    detail = tr("Receiving from %1").arg(host);
  else if (!clients.isEmpty())
    detail = tr("Sharing with %1").arg(clients.join(", "));
  else
    detail = tr("Share this keyboard and mouse");
  m_detail->setText(m_detail->fontMetrics().elidedText(detail, Qt::ElideMiddle, 240));
  m_detail->setToolTip(detail);
  if (server) {
    const auto count = std::ranges::count_if(config.computers(), [](const auto &pc) { return !pc.isNull(); });
    m_layout->setValue(external ? tr("External file") : count == 1 ? tr("1 display") : tr("%1 displays").arg(count));
  }
  m_setup->setValue(server ? tr("Share") : client ? tr("Receive") : tr("Get started"));
  m_game->setVisible(server && deskflow::platform::isWindows());
  const auto reason = lock.reason.startsWith("game: ") ? lock.reason.mid(6) : lock.reason;
  m_game->setValue(lock.locked ? tr("Locked") : tr("Automatic"));
  if (lock.locked && server)
    m_detail->setText(m_detail->fontMetrics().elidedText(tr("Locked · %1").arg(reason), Qt::ElideRight, 240));
  m_game->setToolTip(
      lock.locked ? tr("Cursor locked · %1").arg(reason) : tr("Keep the cursor here in full-screen apps")
  );
  m_layout->setVisible(server);
  m_clipboard->setVisible(server && !external);
  m_clipboard->setEnabled(Settings::isWritable());
  m_clipboard->setChecked(Settings::value(Settings::Server::EnableClipboard).toBool());
  m_clipboard->setToolTip(tr("Changing clipboard sharing restarts the connection."));
  m_security->setText(
      !connected                                                 ? tr("Security")
      : secure                                                   ? tr("Encrypted")
      : Settings::value(Settings::Security::TlsEnabled).toBool() ? tr("TLS enabled")
                                                                 : tr("Unencrypted")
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
  m_update->setEnabled(phase == Idle || phase == UpToDate || phase == Available || phase == Failed);
  m_update->setToolTip(state.error());
  QString text;
  switch (phase) {
  case Idle:
    text = tr("Check now");
    break;
  case Checking:
    text = tr("Checking…");
    break;
  case UpToDate:
    text = tr("Up to date");
    break;
  case Available:
    text = tr("Install build %1").arg(state.release()->build.number);
    m_update->setToolTip(tr("Install and restart Seamline"));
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
    text = tr("Failed · Retry");
    break;
  }
  m_update->setValue(text);
}
} // namespace deskflow::gui
