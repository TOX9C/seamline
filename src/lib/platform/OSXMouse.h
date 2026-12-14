/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Coordinate.h"
#include "deskflow/MouseTypes.h"

#include <QPointF>

namespace deskflow {

class OSXScroll
{
public:
  void add(ScrollDelta delta, QPointF pointsPerUnit);
  QPoint takeFrame(bool smooth);
  bool pending() const;

private:
  QPointF m_fraction;
  QPoint m_remaining;
};

class OSXMouseGesture
{
public:
  enum class Action
  {
    None,
    LookUp,
    PreviousSpace,
    NextSpace,
    MissionControl,
    AppExpose,
    Apps,
    ShowDesktop,
    Back,
    Forward,
    ZoomIn,
    ZoomOut,
    Pan
  };

  struct Result
  {
    Action action = Action::None;
    int points = 0;
  };

  Action button(ButtonID id, bool down);
  Result move(int dx, int dy);
  Action wheel(int delta, int unitsPerNotch);
  bool active() const;

private:
  enum class Phase
  {
    Tap,
    Drag,
    Pan,
    Wheel,
    Done
  };
  ButtonID m_button = kButtonNone;
  Phase m_phase = Phase::Tap;
  QPoint m_distance;
  int m_wheel = 0;
};

} // namespace deskflow
