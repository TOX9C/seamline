/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "Symbols.h"

#include <QPushButton>
#include <QToolButton>
#include <QVariantAnimation>

class QLabel;

namespace deskflow::gui {

//! The state at a glance: grey while idle, amber while seeking or held, blue while sharing
class StatusDot final : public QWidget
{
public:
  enum class Tone
  {
    Idle,
    Seeking,
    Live,
    Held
  };

  explicit StatusDot(QWidget *parent);
  void setTone(Tone tone);

protected:
  void showEvent(QShowEvent *event) override;
  void hideEvent(QHideEvent *event) override;
  void paintEvent(QPaintEvent *event) override;

private:
  //! Pulses only while a connection is sought, the panel is on screen and the system allows motion
  void breathe();

  Tone m_tone = Tone::Idle;
  QVariantAnimation m_pulse;
};

//! One feature as a tile: a switch that fills with colour when it is checkable, a way into its window when not
class PanelTile final : public QPushButton
{
public:
  PanelTile(Symbol icon, const QString &title, bool toggle, QWidget *parent);

  //! The line under the title; \p role "warning" or "danger" draws the eye
  void setDetail(const QString &detail, const QString &role = {});
  //! A busy tile keeps its look but takes no clicks
  void setBusy(bool busy);
  void refreshAppearance();

protected:
  void changeEvent(QEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;

private:
  void fitDetail();

  Symbol m_icon;
  QLabel *m_badge;
  QLabel *m_title;
  QLabel *m_detail;
  QString m_detailText;
};

//! A tool in the bar along the bottom of the panel: its icon over one short label
class PanelTool final : public QToolButton
{
public:
  PanelTool(Symbol icon, const QString &name, QWidget *parent);

  //! \p tone is "action" for a label that asks for a click, "danger" for one that went wrong
  void setLabel(const QString &label, const QString &tone = {});
  //! A busy tool keeps its look but takes no clicks
  void setBusy(bool busy);
  void refreshAppearance();

protected:
  void changeEvent(QEvent *event) override;

private:
  void fitLabel();

  Symbol m_icon;
  QString m_label;
};

} // namespace deskflow::gui
