/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/OSXMouse.h"

#include <algorithm>
#include <cmath>

namespace deskflow {

void OSXScroll::add(ScrollDelta delta, QPointF pointsPerUnit)
{
  auto accumulate = [](double points, double &fraction, int &remaining) {
    if (points == 0)
      return;
    if (points * remaining < 0)
      remaining = 0;
    fraction += points;
    const int whole = qRound(fraction);
    fraction -= whole;
    remaining += whole;
  };
  accumulate(delta.x * pointsPerUnit.x(), m_fraction.rx(), m_remaining.rx());
  accumulate(delta.y * pointsPerUnit.y(), m_fraction.ry(), m_remaining.ry());
}

QPoint OSXScroll::takeFrame(bool smooth)
{
  auto step = [smooth](int points) {
    if (!smooth)
      return points;
    return points > 0 ? (points + 2) / 3 : (points - 2) / 3;
  };
  const QPoint frame(step(m_remaining.x()), step(m_remaining.y()));
  m_remaining -= frame;
  return frame;
}

bool OSXScroll::pending() const
{
  return !m_remaining.isNull();
}

bool OSXMouseGesture::active() const
{
  return m_button != kButtonNone;
}

OSXMouseGesture::Action OSXMouseGesture::button(ButtonID id, bool down)
{
  if (down) {
    if (active()) {
      m_phase = Phase::Done;
    } else if (id == kButtonExtra0 || id == kButtonExtra1) {
      m_button = id;
    }
    return Action::None;
  }
  if (id != m_button || !active())
    return Action::None;
  const auto tap = m_phase == Phase::Tap;
  *this = {};
  if (!tap)
    return Action::None;
  return id == kButtonExtra0 ? Action::LookUp : Action::ZoomIn;
}

OSXMouseGesture::Result OSXMouseGesture::move(int dx, int dy)
{
  if (!active() || m_phase == Phase::Done || m_phase == Phase::Wheel)
    return {};
  if (m_phase == Phase::Pan)
    return {Action::Pan, dy};

  m_distance += QPoint(dx, dy);
  const auto x = m_distance.x();
  const auto y = m_distance.y();
  const auto distance = std::max(std::abs(x), std::abs(y));
  constexpr int clickSlop = 5;
  constexpr int swipeDistance = 32;
  if (distance <= clickSlop)
    return {};

  m_phase = Phase::Drag;
  if (m_button == kButtonExtra1 && std::abs(y) > std::abs(x)) {
    m_phase = Phase::Pan;
    return {Action::Pan, y};
  }
  if (distance < swipeDistance)
    return {};

  m_phase = Phase::Done;
  if (m_button == kButtonExtra1)
    return {x < 0 ? Action::Back : Action::Forward};
  if (std::abs(x) > std::abs(y))
    return {x < 0 ? Action::PreviousSpace : Action::NextSpace};
  return {y < 0 ? Action::MissionControl : Action::AppExpose};
}

OSXMouseGesture::Action OSXMouseGesture::wheel(int delta, int unitsPerNotch)
{
  if (!active() || m_phase == Phase::Done || m_phase == Phase::Pan)
    return Action::None;
  m_phase = Phase::Wheel;
  if ((delta < 0 && m_wheel > 0) || (delta > 0 && m_wheel < 0))
    m_wheel = 0;
  m_wheel += delta;
  if (std::abs(m_wheel) < unitsPerNotch)
    return Action::None;
  m_wheel %= unitsPerNotch;
  if (m_button == kButtonExtra1)
    return delta > 0 ? Action::ZoomIn : Action::ZoomOut;
  m_phase = Phase::Done;
  return delta > 0 ? Action::Apps : Action::ShowDesktop;
}

} // namespace deskflow
