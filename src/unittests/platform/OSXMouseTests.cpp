/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "platform/OSXMouse.h"

#include <QTest>

using deskflow::OSXMouseGesture;
using deskflow::OSXScroll;
using Action = OSXMouseGesture::Action;

class OSXMouseTests : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void fractionalWheel()
  {
    OSXScroll scroll;
    QPoint total;
    for (int i = 0; i < 120; ++i) {
      scroll.add({-1, 1}, {0.1, -0.4});
      total += scroll.takeFrame(false);
      QVERIFY(!scroll.pending());
    }
    QCOMPARE(total, QPoint(-12, -48));
    scroll.add({1, 0}, {0.5, 0.5});
    scroll.takeFrame(false);
    scroll.add({0, 1}, {0.5, 1});
    QCOMPARE(scroll.takeFrame(false), QPoint(0, 1));
  }

  void smoothingPreservesDistance()
  {
    OSXScroll scroll;
    scroll.add({-120, 120}, {0.2, 0.4});
    QPoint total;
    for (int i = 0; i < 20 && scroll.pending(); ++i) {
      const auto step = scroll.takeFrame(true);
      QVERIFY(step.x() <= 0 && step.y() >= 0);
      QVERIFY(!step.isNull() && step.y() < 48);
      total += step;
    }
    QCOMPARE(total, QPoint(-24, 48));
    QVERIFY(!scroll.pending());
  }

  void reverseWithScrollInFlight()
  {
    OSXScroll scroll;
    scroll.add({0, 120}, {1, 0.4});
    QVERIFY(scroll.takeFrame(true).y() > 0);
    scroll.add({0, -30}, {1, 0.4});
    QCOMPARE(scroll.takeFrame(false), QPoint(0, -12));
  }

  void tapsAndCancelledDrags()
  {
    OSXMouseGesture mouse;
    QCOMPARE(mouse.button(kButtonExtra0, true), Action::None);
    QCOMPARE(mouse.move(3, -2).action, Action::None);
    QCOMPARE(mouse.button(kButtonExtra0, false), Action::LookUp);
    QCOMPARE(mouse.button(kButtonExtra0, false), Action::None);
    mouse.button(kButtonExtra1, true);
    QCOMPARE(mouse.button(kButtonExtra1, false), Action::ZoomIn);
    mouse.button(kButtonExtra0, true);
    mouse.move(12, 0);
    mouse.move(-12, 0);
    QCOMPARE(mouse.button(kButtonExtra0, false), Action::None);
    mouse.button(kButtonExtra0, true);
    mouse.button(kButtonExtra1, true);
    QCOMPARE(mouse.button(kButtonExtra1, false), Action::None);
    QCOMPARE(mouse.button(kButtonExtra0, false), Action::None);
    QVERIFY(!mouse.active());
  }

  void swipeOncePerPress()
  {
    auto swipe = [](ButtonID id, int dx, int dy, Action expected) {
      OSXMouseGesture mouse;
      mouse.button(id, true);
      QCOMPARE(mouse.move(dx, dy).action, Action::None);
      QCOMPARE(mouse.move(dx, dy).action, expected);
      QCOMPARE(mouse.move(dx * 4, dy * 4).action, Action::None);
      QCOMPARE(mouse.button(id, false), Action::None);
    };
    swipe(kButtonExtra0, 3, -20, Action::MissionControl);
    swipe(kButtonExtra0, 6, 20, Action::AppExpose);
    swipe(kButtonExtra0, -20, 4, Action::PreviousSpace);
    swipe(kButtonExtra0, 20, 0, Action::NextSpace);
    swipe(kButtonExtra1, -20, 3, Action::Back);
    swipe(kButtonExtra1, 20, 0, Action::Forward);
  }

  void verticalDragScrollsUntilReleased()
  {
    OSXMouseGesture mouse;
    mouse.button(kButtonExtra1, true);
    QCOMPARE(mouse.move(0, 3).action, Action::None);
    auto pan = mouse.move(0, 10);
    QCOMPARE(pan.action, Action::Pan);
    QCOMPARE(pan.points, 13);
    QCOMPARE(mouse.move(100, -17).points, -17);
    QCOMPARE(mouse.button(kButtonExtra1, false), Action::None);
    QCOMPARE(mouse.move(0, 50).action, Action::None);
  }

  void sideButtonWheel()
  {
    OSXMouseGesture mouse;
    mouse.button(kButtonExtra1, true);
    QCOMPARE(mouse.wheel(90, 120), Action::None);
    QCOMPARE(mouse.wheel(30, 120), Action::ZoomIn);
    QCOMPARE(mouse.wheel(-120, 120), Action::ZoomOut);
    QCOMPARE(mouse.move(100, 0).action, Action::None);
    QCOMPARE(mouse.button(kButtonExtra1, false), Action::None);
    mouse.button(kButtonExtra0, true);
    QCOMPARE(mouse.wheel(120, 120), Action::Apps);
    QCOMPARE(mouse.wheel(120, 120), Action::None);
    QCOMPARE(mouse.button(kButtonExtra0, false), Action::None);
    mouse.button(kButtonExtra0, true);
    QCOMPARE(mouse.wheel(-120, 120), Action::ShowDesktop);
    QCOMPARE(mouse.button(kButtonExtra0, false), Action::None);
  }
};

QTEST_APPLESS_MAIN(OSXMouseTests)
#include "OSXMouseTests.moc"
