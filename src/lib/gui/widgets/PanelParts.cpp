/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "PanelParts.h"

#include "gui/Theme.h"

#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QStyle>
#include <QVBoxLayout>

namespace deskflow::gui {
namespace {

constexpr int kTileHeight = 86;
constexpr int kTilePadding = 12;
constexpr int kBadge = 30;
//! Wider labels are cut short, so five tools always share the bar evenly
constexpr int kToolLabelWidth = 64;

//! The tile's icon on a round badge, white on the fill of a tile that is on
QPixmap badge(Symbol icon, bool on, bool opens, bool enabled)
{
  constexpr qreal kRatio = 3;
  QPixmap pixmap(QSize(kBadge, kBadge) * kRatio);
  pixmap.setDevicePixelRatio(kRatio);
  pixmap.fill(Qt::transparent);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(Qt::NoPen);
  painter.setBrush(on ? QColor(255, 255, 255, 56) : theme::color("@tint"));
  painter.drawEllipse(QRectF(0, 0, kBadge, kBadge));
  const auto ink = !enabled ? theme::color("@disabled")
                   : on     ? QColor(Qt::white)
                   : opens  ? theme::color("@accent")
                            : theme::color("@muted");
  constexpr qreal kInset = 7;
  paintSymbol(painter, icon, QRectF(kInset, kInset, kBadge - 2 * kInset, kBadge - 2 * kInset), ink);
  return pixmap;
}

//! Restyles \p widget after a property its style sheet selects on has changed
void repolish(QWidget *widget)
{
  widget->style()->unpolish(widget);
  widget->style()->polish(widget);
}

} // namespace

StatusDot::StatusDot(QWidget *parent) : QWidget(parent)
{
  setFixedSize(24, 24);
  m_pulse.setDuration(1600);
  m_pulse.setStartValue(0.0);
  m_pulse.setEndValue(1.0);
  m_pulse.setEasingCurve(QEasingCurve::OutCubic);
  m_pulse.setLoopCount(-1);
  connect(&m_pulse, &QVariantAnimation::valueChanged, this, [this] { update(); });
}

void StatusDot::setTone(Tone tone)
{
  m_tone = tone;
  breathe();
  update();
}

void StatusDot::showEvent(QShowEvent *event)
{
  QWidget::showEvent(event);
  breathe();
}

void StatusDot::hideEvent(QHideEvent *event)
{
  QWidget::hideEvent(event);
  m_pulse.stop();
}

void StatusDot::paintEvent(QPaintEvent *)
{
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(Qt::NoPen);
  auto color = theme::color(m_tone == Tone::Live ? "@primary" : m_tone == Tone::Idle ? "@control" : "@warning");
  const auto centre = QRectF(rect()).center();
  // a still ring while sharing, one that swells and fades while a connection is sought
  const bool pulsing = m_pulse.state() == QAbstractAnimation::Running;
  const qreal t = pulsing ? m_pulse.currentValue().toReal() : 0;
  const qreal halo = pulsing ? 5 + 6 * t : 4;
  const qreal alpha = pulsing ? .4 * (1 - t) : m_tone == Tone::Idle ? 0 : .2;
  color.setAlphaF(static_cast<float>(alpha));
  painter.setBrush(color);
  painter.drawEllipse(centre, 5 + halo, 5 + halo);
  color.setAlphaF(1);
  painter.setBrush(color);
  painter.drawEllipse(centre, 5, 5);
}

void StatusDot::breathe()
{
  const bool pulse = m_tone == Tone::Seeking && isVisible() && !theme::prefersReducedMotion();
  if (!pulse)
    m_pulse.stop();
  else if (m_pulse.state() != QAbstractAnimation::Running)
    m_pulse.start();
}

PanelTile::PanelTile(Symbol icon, const QString &title, bool toggle, QWidget *parent)
    : QPushButton(parent),
      m_icon(icon),
      m_badge{new QLabel(this)},
      m_title{new QLabel(title, this)},
      m_detail{new QLabel(this)}
{
  setProperty("role", "tile");
  setAccessibleName(title);
  setCheckable(toggle);
  setFixedHeight(kTileHeight);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setCursor(Qt::PointingHandCursor);
  m_title->setObjectName("tileTitle");
  m_detail->setObjectName("tileDetail");
  for (auto *label : {m_title, m_detail}) {
    label->setTextFormat(Qt::PlainText);
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  }
  auto *box = new QVBoxLayout(this);
  box->setContentsMargins(kTilePadding, kTilePadding - 1, kTilePadding, kTilePadding - 1);
  box->setSpacing(0);
  box->addWidget(m_badge);
  box->addStretch();
  box->addWidget(m_title);
  box->addWidget(m_detail);
  for (auto *label : findChildren<QLabel *>())
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
  if (toggle)
    connect(this, &QPushButton::toggled, this, &PanelTile::refreshAppearance);
}

void PanelTile::setDetail(const QString &detail, const QString &role)
{
  m_detailText = detail;
  m_detail->setProperty("role", role);
  repolish(m_detail);
  fitDetail();
  setAccessibleDescription(detail);
}

void PanelTile::setBusy(bool busy)
{
  setAttribute(Qt::WA_TransparentForMouseEvents, busy);
  setFocusPolicy(busy ? Qt::NoFocus : Qt::StrongFocus);
}

void PanelTile::refreshAppearance()
{
  const bool on = isCheckable() && isChecked() && isEnabled();
  const auto role = QString::fromLatin1(on ? "tileOn" : "tile");
  if (property("role").toString() != role) {
    setProperty("role", role);
    // the labels take their colour from the tile, so they restyle with it
    for (auto *widget :
         {static_cast<QWidget *>(this), static_cast<QWidget *>(m_title), static_cast<QWidget *>(m_detail)})
      repolish(widget);
  }
  m_badge->setPixmap(badge(m_icon, on, !isCheckable(), isEnabled()));
}

void PanelTile::changeEvent(QEvent *event)
{
  QPushButton::changeEvent(event);
  if (event->type() == QEvent::EnabledChange) {
    setCursor(isEnabled() ? Qt::PointingHandCursor : Qt::ArrowCursor);
    refreshAppearance();
  } else if (event->type() == QEvent::StyleChange || event->type() == QEvent::FontChange) {
    fitDetail();
  }
}

void PanelTile::resizeEvent(QResizeEvent *event)
{
  QPushButton::resizeEvent(event);
  fitDetail();
}

void PanelTile::fitDetail()
{
  const int room = width() - 2 * kTilePadding;
  m_detail->setText(room > 0 ? m_detail->fontMetrics().elidedText(m_detailText, Qt::ElideRight, room) : m_detailText);
}

PanelTool::PanelTool(Symbol icon, const QString &name, QWidget *parent) : QToolButton(parent), m_icon(icon)
{
  setAccessibleName(name);
  setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
  setAutoRaise(true);
  setIconSize(QSize(18, 18));
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setCursor(Qt::PointingHandCursor);
  setFocusPolicy(Qt::StrongFocus);
  setLabel(name);
}

void PanelTool::setLabel(const QString &label, const QString &tone)
{
  m_label = label;
  fitLabel();
  if (property("tone").toString() != tone) {
    setProperty("tone", tone);
    repolish(this);
    refreshAppearance();
  }
}

void PanelTool::setBusy(bool busy)
{
  setAttribute(Qt::WA_TransparentForMouseEvents, busy);
  setFocusPolicy(busy ? Qt::NoFocus : Qt::StrongFocus);
}

void PanelTool::refreshAppearance()
{
  const auto tone = property("tone").toString();
  const auto *token = !isEnabled()       ? "@disabled"
                      : tone == "action" ? "@accent"
                      : tone == "danger" ? "@danger"
                                         : "@muted";
  setIcon(QIcon(symbolPixmap(m_icon, 18, QString::fromLatin1(token))));
}

void PanelTool::changeEvent(QEvent *event)
{
  QToolButton::changeEvent(event);
  if (event->type() == QEvent::EnabledChange)
    refreshAppearance();
  else if (event->type() == QEvent::StyleChange || event->type() == QEvent::FontChange)
    fitLabel();
}

void PanelTool::fitLabel()
{
  const auto fitted = fontMetrics().elidedText(m_label, Qt::ElideRight, kToolLabelWidth);
  if (fitted != text())
    setText(fitted);
}

} // namespace deskflow::gui
