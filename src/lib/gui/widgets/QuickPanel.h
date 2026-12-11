/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Enums.h"
#include "common/Settings.h"
#include "gui/core/CursorLockStatus.h"
#include "gui/update/Update.h"

#include <QWidget>

class QLabel;
class QPushButton;
class ServerConfig;

namespace deskflow::gui {

class PanelRow;
class QuickPanel : public QWidget
{
  Q_OBJECT
public:
  explicit QuickPanel(QWidget *parent = nullptr);
  void refresh(
      const ServerConfig &config, Settings::CoreMode mode, core::ProcessState process, core::ConnectionState connection,
      const QStringList &clients, const CursorLockStatus &lock, bool secure
  );
  void setUpdate(const update::Machine &state);
  void setFingerprintAvailable(bool available);
  static QPixmap screens(int count, int primary, int laptop, bool locked = false);
  static QString dialogStyle();

Q_SIGNALS:
  void toggleSharing();
  void setupRequested();
  void layoutRequested();
  void gameRequested();
  void clipboardChanged(bool enabled);
  void updateRequested();
  void settingsRequested();
  void fingerprintRequested();
  void logsRequested();

private:
  QLabel *m_map;
  QLabel *m_status;
  QLabel *m_detail;
  QPushButton *m_toggle;
  PanelRow *m_game;
  PanelRow *m_layout;
  PanelRow *m_clipboard;
  PanelRow *m_setup;
  QPushButton *m_security;
  PanelRow *m_update;
};

} // namespace deskflow::gui
