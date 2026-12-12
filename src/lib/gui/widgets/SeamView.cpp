/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SeamView.h"

#include "gui/Theme.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>

namespace deskflow::gui {
namespace {

constexpr int kHeight = 104;
constexpr int kSlideMs = 420;
constexpr qreal kApart = 26;
constexpr qreal kTogether = 5;
constexpr qreal kOuterRadius = 13;
constexpr qreal kInnerRadius = 3;
constexpr qreal kPadding = 14;

QColor faded(QColor color, qreal alpha)
{
  color.setAlphaF(static_cast<float>(alpha));
  return color;
}

//! A screen whose corners are sharper on the side that faces the other one
QPainterPath screenShape(const QRectF &box, qreal left, qreal right)
{
  QPainterPath path;
  path.moveTo(box.left() + left, box.top());
  path.lineTo(box.right() - right, box.top());
  path.quadTo(box.topRight(), box.topRight() + QPointF(0, right));
  path.lineTo(box.right(), box.bottom() - right);
  path.quadTo(box.bottomRight(), box.bottomRight() - QPointF(right, 0));
  path.lineTo(box.left() + left, box.bottom());
  path.quadTo(box.bottomLeft(), box.bottomLeft() - QPointF(0, left));
  path.lineTo(box.left(), box.top() + left);
  path.quadTo(box.topLeft(), box.topLeft() + QPointF(left, 0));
  return path;
}

} // namespace

SeamView::SeamView(QWidget *parent) : QWidget(parent)
{
  setObjectName("seam");
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setFixedHeight(kHeight);
  m_slide.setDuration(kSlideMs);
  m_slide.setEasingCurve(QEasingCurve::OutCubic);
  connect(&m_slide, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
    m_joined = value.toReal();
    update();
  });
}

void SeamView::setSides(const Side &here, const Side &there, State state)
{
  if (here == m_here && there == m_there && state == m_state)
    return;
  m_here = here;
  m_there = there;
  m_state = state;
  const qreal target = state == State::Joined || state == State::Held ? 1 : 0;
  const bool sliding = m_slide.state() == QAbstractAnimation::Running;
  if (target != (sliding ? m_slide.endValue().toReal() : m_joined)) {
    m_slide.stop();
    if (isVisible()) {
      m_slide.setStartValue(m_joined);
      m_slide.setEndValue(target);
      m_slide.start();
    } else {
      m_joined = target;
    }
  }
  update();
}

void SeamView::paintEvent(QPaintEvent *)
{
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  // the seam is a little taller than the screens it joins
  const auto area = QRectF(rect()).adjusted(0, 5, 0, -5);
  const qreal gap = kApart + (kTogether - kApart) * m_joined;
  const qreal width = (area.width() - gap) / 2;
  paintSide(painter, QRectF(area.left(), area.top(), width, area.height()), m_here, true);
  paintSide(painter, QRectF(area.right() - width, area.top(), width, area.height()), m_there, false);
  paintSeam(painter, QRectF(area.left() + width, 0, gap, height()));
}

void SeamView::paintSide(QPainter &painter, const QRectF &box, const Side &side, bool left) const
{
  const qreal inner = kOuterRadius + (kInnerRadius - kOuterRadius) * m_joined;
  const auto shape = screenShape(box, left ? kOuterRadius : inner, left ? inner : kOuterRadius);
  painter.fillPath(shape, theme::color("@card"));
  // light from the seam falls on both screens
  QLinearGradient light(left ? box.topRight() : box.topLeft(), left ? box.topLeft() : box.topRight());
  const auto glow = theme::color(m_state == State::Held ? "@warning" : "@seam");
  light.setColorAt(0, faded(glow, .26 * m_joined));
  light.setColorAt(.75, faded(glow, 0));
  painter.fillPath(shape, light);

  const bool lit = left || m_state == State::Joined || m_state == State::Held;
  const auto text = box.adjusted(kPadding, kPadding, -kPadding, -kPadding);
  paintSymbol(
      painter, side.symbol, QRectF(text.left(), text.top(), 22, 22), theme::color(lit ? "@accent" : "@disabled")
  );

  auto font = this->font();
  font.setPixelSize(12);
  font.setWeight(QFont::Normal);
  painter.setFont(font);
  painter.setPen(theme::color("@muted"));
  QFontMetricsF metrics(font);
  painter.drawText(text, Qt::AlignLeft | Qt::AlignBottom, metrics.elidedText(side.note, Qt::ElideRight, text.width()));
  const qreal noteHeight = metrics.height();
  font.setPixelSize(14);
  font.setWeight(QFont::DemiBold);
  painter.setFont(font);
  painter.setPen(theme::color(lit ? "@ink" : "@muted"));
  metrics = QFontMetricsF(font);
  painter.drawText(
      text.adjusted(0, 0, 0, -noteHeight - 1), Qt::AlignLeft | Qt::AlignBottom,
      metrics.elidedText(side.name, Qt::ElideMiddle, text.width())
  );
}

void SeamView::paintSeam(QPainter &painter, const QRectF &gap) const
{
  const qreal x = gap.center().x();
  const auto line = [&](const QBrush &brush, qreal width) {
    QPen pen(brush, width, Qt::SolidLine, Qt::RoundCap);
    painter.setPen(pen);
    painter.drawLine(QPointF(x, gap.top() + 2), QPointF(x, gap.bottom() - 2));
  };
  if (m_joined < 1) {
    QPen pen(
        faded(theme::color(m_state == State::Reaching ? "@warning" : "@control"), 1 - m_joined), 2, Qt::CustomDashLine,
        Qt::RoundCap
    );
    pen.setDashPattern({.1, 3.4});
    painter.setPen(pen);
    painter.drawLine(QPointF(x, gap.top() + 8), QPointF(x, gap.bottom() - 8));
  }
  if (m_joined > 0) {
    QLinearGradient thread(gap.topLeft(), gap.bottomLeft());
    const bool held = m_state == State::Held;
    thread.setColorAt(0, faded(theme::color(held ? "@warning" : "@seam"), m_joined));
    thread.setColorAt(1, faded(theme::color(held ? "@warning" : "@thread"), m_joined));
    line(thread, 3);
  }
}

} // namespace deskflow::gui
