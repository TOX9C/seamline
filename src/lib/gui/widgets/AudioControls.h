/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QWidget>

class QSlider;
class QPushButton;

namespace deskflow::gui {

class AudioControls : public QWidget
{
  Q_OBJECT
public:
  explicit AudioControls(QWidget *parent);
  void refresh(bool sending, bool playing);

private:
  QSlider *m_volume;
  QPushButton *m_mixer;
  QString m_key;
};

} // namespace deskflow::gui
