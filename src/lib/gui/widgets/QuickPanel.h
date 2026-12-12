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
class QLabel;
class QPushButton;
class ServerConfig;

namespace deskflow::gui {

class AudioControls;
class PanelRow;
class SeamView;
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
  void refreshSeam(
      Settings::CoreMode mode, bool configured, bool running, bool connected, bool locked, const QStringList &clients
  );
  void refreshMicrophone();
  void refreshAudio(bool client, bool server, bool connected, bool busy, const QString &audioState);

  SeamView *m_seam;
  QWidget *m_sharing;
  QPushButton *m_settings;
  QLabel *m_status;
  QLabel *m_detail;
  QPushButton *m_toggle;
  PanelRow *m_game;
  PanelRow *m_layout;
  PanelRow *m_clipboard;
  PanelRow *m_sendAudio;
  PanelRow *m_playAudio;
  AudioControls *m_audioControls;
  PanelRow *m_microphone;
  QComboBox *m_input;
  QWidget *m_inputRow;
  int m_contentHeight = 0;
#ifdef Q_OS_MACOS
  QList<audio::Microphone> m_devices;
#endif
  bool m_connected = false;
  bool m_busy = false;
  QString m_microphoneState;
  PanelRow *m_setup;
  QPushButton *m_security;
  QPushButton *m_logs;
  PanelRow *m_update;
};

} // namespace deskflow::gui
