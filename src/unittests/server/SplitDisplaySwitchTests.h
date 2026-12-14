/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "base/Log.h"
#include "deskflow/ipc/CoreIpcServer.h"

#include <QObject>
#include <QTemporaryDir>

class SplitDisplaySwitchTests : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void initTestCase();
  void screenshotFollowsEntryAndIsReadOnce();
  void unknownClipboardSequenceAlwaysReads();
  void independentSelectionRemainsSeparate();
  void legacyClientReceivesBothIdsFromOneRead();
  void clipboardGrabAfterEntrySendsOneImage();
  void failedClipboardReadRetriesAndOversizeIsNotSent();
  void dragAcrossWindows_keepsButtonAndFocusOnMac();
  void dragAwayOrRelease_cancelsTransfer();
  void dragWithMissingDisplay_doesNotTransfer();
  void dragWhenLayoutChanges_cancelsTransfer();
  void dragWhenDisplayUnplugged_cancelsTransfer();
  void dragWithLockOrRightButton_doesNotTransfer();
  void dragOutsideSplitLayout_doesNotTransfer();
  void physicalKeys_followBothMacDisplays();
  void delayedSwitch_entersTheDisplayItWaitedFor();
  void failedLeave_keepsRoutingFromTheServer();
  void hotkeySwitch_toClientWithoutDisplayList_canLeaveAgain();
  void hotkeySwitch_savedPositionOffEveryDisplay_entersNearestDisplay();
  void hotkeySwitch_cursorOnDisplayWithoutCell_entersDisplayWithCell();
  void hotkeySwitch_wholeComputerLayout_entersWholeComputer();
  void screensaverEnd_onClientWithoutDisplayList_canLeaveAgain();
  void activeDisplayUnplugged_routesFromDisplayUnderCursor();
  void reloadWholeToSplit_whileOnMac_canLeaveAgain();
  void reloadSplitToWhole_whileOnMac_canLeaveAgain();

private:
  Log m_log;
  QTemporaryDir m_settingsDir;
  //! the server reports connections to the GUI through it; it never listens here
  deskflow::core::ipc::CoreIpcServer m_ipcServer{nullptr};
};
