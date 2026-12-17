/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "common/Enums.h"
#include "common/Settings.h"
#include "gui/core/CursorLockStatus.h"
#include "gui/update/Update.h"

#ifdef Q_OS_MACOS
#include "common/MacMicrophones.h"
#endif

#include <QWidget>

class QComboBox;
class QGridLayout;
class QLabel;
class QPushButton;
class ServerConfig;

namespace deskflow::gui {

class AudioControls;
class PanelTile;
class PanelTool;
class StatusDot;
class QuickPanel : public QWidget
{
  Q_OBJECT
public:
  explicit QuickPanel(QWidget *parent = nullptr);
  void refresh(
      const ServerConfig &config, Settings::CoreMode mode, core::ProcessState process, core::ConnectionState connection,
      const QStringList &clients, const CursorLockStatus &lock, bool secure, const QString &audioState = {},
      const QString &microphoneState = {}
  );
  void setUpdate(const update::Machine &state);
  void setFingerprintAvailable(bool available);
  //! The name people know \p executable by, such as "Google Chrome" for chrome.exe
  static QString appName(const QString &executable);
  void refreshAppearance();

Q_SIGNALS:
  void toggleSharing();
  void setupRequested();
  void layoutRequested();
  void gameRequested();
  void microphoneChanged(bool enabled, const QString &device);
  void audioChanged(bool enabled);
  void clipboardChanged(bool enabled);
  void updateRequested();
  void settingsRequested();
  void fingerprintRequested();
  void logsRequested();
  void contentHeightChanged();

protected:
  bool event(QEvent *event) override;
  void showEvent(QShowEvent *event) override;

private:
  //! Shows who is on the other side and returns it in words
  QString refreshConnection(
      Settings::CoreMode mode, bool configured, bool running, bool connected, bool locked, const QStringList &clients
  );
  //! Places the tiles that apply two to a row
  void arrangeTiles();
  void refreshMicrophone();
  void refreshAudio(bool client, bool server, bool connected, bool busy, const QString &audioState);

  QWidget *m_connection;
  StatusDot *m_dot;
  QWidget *m_sharing;
  PanelTool *m_settings;
  QLabel *m_status;
  QLabel *m_detail;
  QPushButton *m_toggle;
  PanelTile *m_game;
  PanelTile *m_layout;
  PanelTile *m_clipboard;
  PanelTile *m_sendAudio;
  PanelTile *m_playAudio;
  AudioControls *m_audioControls;
  PanelTile *m_microphone;
  QComboBox *m_input;
  QWidget *m_inputRow;
  QLabel *m_inputIcon;
  QWidget *m_levels;
  QWidget *m_volumeRow;
  QLabel *m_volumeIcon;
  QGridLayout *m_tiles;
  int m_contentHeight = 0;
#ifdef Q_OS_MACOS
  QList<audio::Microphone> m_devices;
#endif
  bool m_connected = false;
  bool m_busy = false;
  QString m_microphoneState;
  PanelTool *m_setup;
  PanelTool *m_security;
  PanelTool *m_logs;
  PanelTool *m_update;
};

} // namespace deskflow::gui
