/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QPixmap>
#include <QRectF>

class QColor;
class QPainter;

//! The line icons of the app: one grid, one stroke, coloured by the theme
namespace deskflow::gui {

enum class Symbol
{
  Game,
  Display,
  Clipboard,
  Audio,
  Microphone,
  Setup,
  Update,
  Shield,
  Gear,
  Logs,
  Chevron,
  Plus,
  Trash,
  Close,
  Search,
  Up,
  Down,
  Detach,
  Attach
};

//! Draws \p kind into \p box
void paintSymbol(QPainter &painter, Symbol kind, const QRectF &box, const QColor &color);

//! \p kind alone, \p size points square, in the colour of the theme token
QPixmap symbolPixmap(Symbol kind, int size, const QString &token);

//! \p kind on a tinted 32 point tile, as the rows of the main window show it
QPixmap symbolTile(Symbol kind);

} // namespace deskflow::gui
