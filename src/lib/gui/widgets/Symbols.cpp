/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "Symbols.h"

#include "gui/Theme.h"

#include <QPainter>
#include <QPainterPath>

#include <cmath>
#include <numbers>

namespace deskflow::gui {
namespace {

constexpr qreal kGrid = 24;
constexpr qreal kStroke = 1.8;
constexpr qreal kPixmapRatio = 3;

QPixmap canvas(int size)
{
  QPixmap pixmap(QSize(size, size) * kPixmapRatio);
  pixmap.setDevicePixelRatio(kPixmapRatio);
  pixmap.fill(Qt::transparent);
  return pixmap;
}

QPainterPath gear()
{
  constexpr int kTeeth = 8;
  constexpr qreal kStep = 2 * std::numbers::pi / kTeeth;
  QPolygonF outline;
  for (int tooth = 0; tooth < kTeeth; ++tooth) {
    // a tooth is two points on the outer circle between two on the inner one
    for (const auto &[turn, radius] : {std::pair{-.31, 7.3}, {-.17, 10.}, {.17, 10.}, {.31, 7.3}}) {
      const auto angle = (tooth + turn) * kStep;
      outline << QPointF(12 + radius * std::cos(angle), 12 + radius * std::sin(angle));
    }
  }
  QPainterPath path;
  path.addPolygon(outline);
  path.closeSubpath();
  path.addEllipse(QPointF(12, 12), 3, 3);
  return path;
}

QPainterPath outline(Symbol kind)
{
  QPainterPath path;
  const auto line = [&path](qreal x1, qreal y1, qreal x2, qreal y2) {
    path.moveTo(x1, y1);
    path.lineTo(x2, y2);
  };
  switch (kind) {
  case Symbol::Display:
    path.addRoundedRect(QRectF(2, 3, 20, 14), 2, 2);
    line(12, 17, 12, 21);
    line(8, 21, 16, 21);
    break;
  case Symbol::Microphone:
    path.addRoundedRect(QRectF(8.5, 2, 7, 12), 3.5, 3.5);
    path.moveTo(5, 10);
    path.cubicTo(5, 20, 19, 20, 19, 10);
    line(12, 18, 12, 22);
    line(9, 22, 15, 22);
    break;
  case Symbol::Audio:
    path.moveTo(3, 9);
    path.lineTo(7, 9);
    path.lineTo(12, 5);
    path.lineTo(12, 19);
    path.lineTo(7, 15);
    path.lineTo(3, 15);
    path.closeSubpath();
    path.moveTo(16, 9);
    path.quadTo(19, 12, 16, 15);
    path.moveTo(19, 6);
    path.quadTo(24, 12, 19, 18);
    break;
  case Symbol::Clipboard:
    path.addRoundedRect(QRectF(8, 7, 12, 14), 2, 2);
    path.moveTo(5, 17);
    path.quadTo(3, 17, 3, 15);
    path.lineTo(3, 4);
    path.quadTo(3, 2, 5, 2);
    path.lineTo(13, 2);
    path.quadTo(15, 2, 15, 4);
    break;
  case Symbol::Game:
    path.moveTo(8, 6);
    path.lineTo(16, 6);
    path.cubicTo(22, 6, 24, 24, 18, 18);
    path.lineTo(15, 15);
    path.lineTo(9, 15);
    path.lineTo(6, 18);
    path.cubicTo(0, 24, 2, 6, 8, 6);
    line(6, 11, 10, 11);
    line(8, 9, 8, 13);
    line(15, 12, 15.01, 12);
    line(18, 10, 18.01, 10);
    break;
  case Symbol::Shield:
    path.moveTo(12, 2);
    path.lineTo(20, 5);
    path.quadTo(22, 17, 12, 22);
    path.quadTo(2, 17, 4, 5);
    path.closeSubpath();
    path.moveTo(8.5, 12);
    path.lineTo(11, 14.5);
    path.lineTo(15.5, 9.5);
    break;
  case Symbol::Update:
    path.arcMoveTo(QRectF(4, 4, 16, 16), 18);
    path.arcTo(QRectF(4, 4, 16, 16), 18, 300);
    path.moveTo(20, 4);
    path.lineTo(20, 10);
    path.lineTo(14, 10);
    break;
  case Symbol::Setup:
    for (const auto &[x, y] : {std::pair{8., 7.}, {16., 17.}}) {
      line(2, y, x - 3, y);
      line(x + 3, y, 22, y);
      path.addEllipse(QPointF(x, y), 3, 3);
    }
    break;
  case Symbol::Gear:
    return gear();
  case Symbol::Logs:
    path.addRoundedRect(QRectF(4, 2, 16, 20), 2, 2);
    line(8, 8, 16, 8);
    line(8, 12, 16, 12);
    line(8, 16, 13, 16);
    break;
  case Symbol::Chevron:
    path.moveTo(9, 5);
    path.lineTo(16, 12);
    path.lineTo(9, 19);
    break;
  case Symbol::Plus:
    line(12, 5, 12, 19);
    line(5, 12, 19, 12);
    break;
  case Symbol::Trash:
    line(4, 6, 20, 6);
    path.moveTo(9, 6);
    path.lineTo(9, 3);
    path.lineTo(15, 3);
    path.lineTo(15, 6);
    path.moveTo(6, 6);
    path.lineTo(7, 21);
    path.lineTo(17, 21);
    path.lineTo(18, 6);
    line(10, 10.5, 10, 16.5);
    line(14, 10.5, 14, 16.5);
    break;
  case Symbol::Close:
    line(6, 6, 18, 18);
    line(18, 6, 6, 18);
    break;
  case Symbol::Search:
    path.addEllipse(QPointF(10.5, 10.5), 6.5, 6.5);
    line(15.5, 15.5, 21, 21);
    break;
  case Symbol::Up:
    path.moveTo(5, 15);
    path.lineTo(12, 8);
    path.lineTo(19, 15);
    break;
  case Symbol::Down:
    path.moveTo(5, 9);
    path.lineTo(12, 16);
    path.lineTo(19, 9);
    break;
  case Symbol::Detach:
  case Symbol::Attach: {
    // a window with an arrow that leaves it, or comes back to it
    path.moveTo(11, 4);
    path.lineTo(4, 4);
    path.lineTo(4, 20);
    path.lineTo(20, 20);
    path.lineTo(20, 13);
    line(11, 13, 20, 4);
    const bool leaves = kind == Symbol::Detach;
    path.moveTo(leaves ? QPointF(14.5, 4) : QPointF(16.5, 13));
    path.lineTo(leaves ? QPointF(20, 4) : QPointF(11, 13));
    path.lineTo(leaves ? QPointF(20, 9.5) : QPointF(11, 7.5));
    break;
  }
  }
  return path;
}

} // namespace

void paintSymbol(QPainter &painter, Symbol kind, const QRectF &box, const QColor &color)
{
  painter.save();
  painter.setRenderHint(QPainter::Antialiasing);
  painter.translate(box.topLeft());
  painter.scale(box.width() / kGrid, box.height() / kGrid);
  painter.setPen(QPen(color, kStroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  painter.setBrush(Qt::NoBrush);
  painter.drawPath(outline(kind));
  painter.restore();
}

QPixmap symbolPixmap(Symbol kind, int size, const QString &token)
{
  auto pixmap = canvas(size);
  QPainter painter(&pixmap);
  paintSymbol(painter, kind, QRectF(0, 0, size, size), theme::color(token));
  return pixmap;
}

QPixmap symbolTile(Symbol kind)
{
  auto pixmap = canvas(32);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.setPen(Qt::NoPen);
  painter.setBrush(theme::color("@tint"));
  painter.drawRoundedRect(QRectF(0, 0, 32, 32), 9, 9);
  paintSymbol(painter, kind, QRectF(6, 6, 20, 20), theme::color("@accent"));
  return pixmap;
}

} // namespace deskflow::gui
