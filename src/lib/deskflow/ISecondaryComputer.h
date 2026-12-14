/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2003 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Coordinate.h"
#include "common/Settings.h"
#include "deskflow/MouseTypes.h"

#include <QPointF>

#include <algorithm>

//! Secondary computer interface
/*!
This interface defines the methods common to all platform dependent
secondary computer implementations.
*/
class ISecondaryComputer
{
public:
  ISecondaryComputer()
      : m_scrollScale(
            scrollScale(Settings::Client::XScrollScale, Settings::Client::InvertXScroll),
            scrollScale(Settings::Client::YScrollScale, Settings::Client::InvertYScroll)
        )
  {
  }

  virtual ~ISecondaryComputer() = default;
  //! @name accessors
  //@{

  //! Fake mouse press/release
  /*!
  Synthesize a press or release of mouse button \c id.
  */
  virtual void fakeMouseButton(ButtonID id, bool press) = 0;

  //! Fake mouse move
  /*!
  Synthesize a mouse move to the absolute coordinates \c x,y.
  */
  virtual void fakeMouseMove(int32_t x, int32_t y) = 0;

  //! Fake mouse move
  /*!
  Synthesize a mouse move to the relative coordinates \c dx,dy.
  */
  virtual void fakeMouseRelativeMove(int32_t dx, int32_t dy) const = 0;

  //! Synthesize a wheel event using the client's per-axis speed and direction.
  virtual void fakeMouseWheel(ScrollDelta delta) const = 0;

  ScrollDelta applyScrollModifier(ScrollDelta delta) const
  {
    return {static_cast<int32_t>(delta.x * m_scrollScale.x()), static_cast<int32_t>(delta.y * m_scrollScale.y())};
  }

protected:
  const QPointF m_scrollScale;

private:
  static double scrollScale(const QString &speed, const QString &reverse)
  {
    const auto scale = std::clamp(Settings::value(speed).toDouble(), 0.1, 10.0);
    return Settings::value(reverse).toBool() ? -scale : scale;
  }
};
