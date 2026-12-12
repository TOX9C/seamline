/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "Symbols.h"

#include <QVariantAnimation>
#include <QWidget>

namespace deskflow::gui {

//! Two computers drawn as two screens, which meet at a lit seam while they share input
class SeamView : public QWidget
{
  Q_OBJECT
public:
  enum class State
  {
    Apart,    //!< nothing is shared
    Reaching, //!< running, with nobody on the other side yet
    Joined,   //!< sharing
    Held      //!< sharing, but the cursor may not cross
  };

  struct Side
  {
    Symbol symbol;
    QString name;
    QString note;
    bool operator==(const Side &) const = default;
  };

  explicit SeamView(QWidget *parent);
  void setSides(const Side &here, const Side &there, State state);

protected:
  void paintEvent(QPaintEvent *event) override;

private:
  void paintSide(QPainter &painter, const QRectF &box, const Side &side, bool left) const;
  void paintSeam(QPainter &painter, const QRectF &gap) const;

  Side m_here{Symbol::Display, {}, {}};
  Side m_there{Symbol::Display, {}, {}};
  State m_state = State::Apart;
  //! 0 with the screens apart, 1 with them joined
  qreal m_joined = 0;
  QVariantAnimation m_slide;
};

} // namespace deskflow::gui
