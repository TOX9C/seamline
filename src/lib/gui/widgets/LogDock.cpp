/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "LogDock.h"
#include "LogWidget.h"
#include "SearchWidget.h"
#include "Symbols.h"
#include "gui/Theme.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

using namespace deskflow::gui;

LogDock::LogDock(QWidget *parent)
    : QDockWidget(tr("Logs"), parent),
      m_textLog{new LogWidget(this)},
      m_btnClose{new QPushButton(this)},
      m_btnFloat{new QPushButton(this)},
      m_lblTitle{new QLabel(tr("Logs"), this)},
      m_searchWidget{new SearchWidget(this)}
{
  connect(m_searchWidget, &SearchWidget::findNext, m_textLog, &LogWidget::findNext);
  connect(m_searchWidget, &SearchWidget::findPrevious, m_textLog, &LogWidget::findPrevious);

  constexpr QSize kIconSize(16, 16);
  constexpr QSize kButtonSize(28, 28);
  for (auto *button : {m_btnFloat, m_btnClose}) {
    button->setFixedSize(kButtonSize);
    button->setFlat(true);
    button->setIconSize(kIconSize);
    theme::setRole(button, QStringLiteral("icon"));
  }
  theme::setRole(m_lblTitle, QStringLiteral("section"));

  m_btnFloat->setCheckable(true);
  m_btnFloat->setToolTip(tr("Detach from window"));
  connect(m_btnFloat, &QPushButton::toggled, this, &LogDock::setFloating);

  m_btnClose->setToolTip(tr("Close logs"));
  connect(m_btnClose, &QPushButton::clicked, this, &QDockWidget::hide);

  auto titleWidget = new QWidget(this);
  titleWidget->installEventFilter(this);

  auto titleLayout = new QHBoxLayout(titleWidget);
  titleLayout->setContentsMargins(24, 6, 18, 6);
  titleLayout->setSpacing(2);
  titleLayout->addWidget(m_lblTitle);
  titleLayout->addWidget(m_searchWidget, 1);
  titleLayout->addWidget(m_btnFloat);
  titleLayout->addWidget(m_btnClose);
  setTitleBarWidget(titleWidget);

  auto bodyWidget = new QWidget(this);
  auto bodyLayout = new QVBoxLayout(bodyWidget);
  bodyLayout->setContentsMargins(18, 0, 18, 16);
  bodyLayout->addWidget(m_textLog);
  setWidget(bodyWidget);

  setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetFloatable);
  setAllowedAreas(Qt::BottomDockWidgetArea);
  refreshIcons();
}

void LogDock::refreshIcons()
{
  m_btnClose->setIcon(QIcon(symbolPixmap(Symbol::Close, 16, "@muted")));
  m_btnFloat->setIcon(QIcon(symbolPixmap(isFloating() ? Symbol::Attach : Symbol::Detach, 16, "@muted")));
}

void LogDock::appendLine(const QString &msg)
{
  m_textLog->appendLine(msg);
}

void LogDock::setFloating(bool floating)
{
  if (floating) {
    m_btnFloat->setToolTip(tr("Attach to window"));
    setWindowFlags(Qt::Dialog);
  } else {
    m_btnFloat->setToolTip(tr("Detach from window"));
    m_btnFloat->setIcon(QIcon::fromTheme(QStringLiteral("window-minimize-pip")));
    setWindowFlags(Qt::Widget);
  }
  m_lblTitle->setVisible(!floating);
  m_btnClose->setVisible(!floating);
  show();
  refreshIcons();
}

bool LogDock::eventFilter(QObject *watched, QEvent *event)
{
  // Filter out doubleclick on the titlebar, we only want the dock to float if the user users the button on the dock
  if (watched == titleBarWidget() && event->type() == QEvent::MouseButtonDblClick)
    return true;
  return false;
}

void LogDock::changeEvent(QEvent *e)
{
  QDockWidget::changeEvent(e);
  if (e->type() == QEvent::PaletteChange)
    refreshIcons();
  if (e->type() != QEvent::LanguageChange)
    return;

  setWindowTitle(tr("Logs"));
  m_lblTitle->setText(tr("Logs"));
  m_btnFloat->setToolTip(tr("Detach from window"));
  m_btnClose->setToolTip(tr("Close logs"));
  if (isFloating())
    m_btnFloat->setToolTip(tr("Attach to window"));
  else
    m_btnFloat->setToolTip(tr("Detach from window"));
}
