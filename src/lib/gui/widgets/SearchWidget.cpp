/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "SearchWidget.h"

#include "Symbols.h"
#include "gui/Theme.h"

#include <QEvent>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QPushButton>

using namespace deskflow::gui;

SearchWidget::SearchWidget(QWidget *parent)
    : QWidget{parent},
      m_btnToggle{new QPushButton(this)},
      m_btnNext{new QPushButton(this)},
      m_btnPrev{new QPushButton(this)},
      m_searchLine{new QLineEdit(this)}
{
  m_btnToggle->setCheckable(true);
  refreshIcons();
  for (auto *button : {m_btnToggle, m_btnNext, m_btnPrev}) {
    button->setFixedSize(28, 28);
    button->setFlat(true);
    button->setIconSize(QSize(16, 16));
    theme::setRole(button, QStringLiteral("icon"));
  }

  connect(m_btnToggle, &QPushButton::toggled, this, &SearchWidget::toggleVisible);
  connect(m_btnNext, &QPushButton::clicked, this, &SearchWidget::next);
  connect(m_btnPrev, &QPushButton::clicked, this, &SearchWidget::previous);
  connect(m_searchLine, &QLineEdit::returnPressed, this, &SearchWidget::next);

  setText();

  auto mainLayout = new QHBoxLayout;
  mainLayout->setContentsMargins(12, 0, 0, 0);
  mainLayout->setSpacing(2);
  mainLayout->addStretch();
  mainLayout->addWidget(m_searchLine, 100);
  mainLayout->addWidget(m_btnPrev);
  mainLayout->addWidget(m_btnNext);
  mainLayout->addWidget(m_btnToggle);

  setLayout(mainLayout);
  toggleVisible();
  adjustSize();
}

void SearchWidget::changeEvent(QEvent *e)
{
  QWidget::changeEvent(e);
  if (e->type() == QEvent::LanguageChange)
    setText();
  else if (e->type() == QEvent::PaletteChange)
    refreshIcons();
}

void SearchWidget::refreshIcons()
{
  m_btnToggle->setIcon(QIcon(symbolPixmap(Symbol::Search, 16, "@muted")));
  m_btnNext->setIcon(QIcon(symbolPixmap(Symbol::Down, 16, "@muted")));
  m_btnPrev->setIcon(QIcon(symbolPixmap(Symbol::Up, 16, "@muted")));
}

void SearchWidget::toggleVisible(bool visible)
{
  m_searchLine->setVisible(visible);
  m_btnNext->setVisible(visible);
  m_btnPrev->setVisible(visible);
  if (visible)
    m_searchLine->setFocus();
}

void SearchWidget::setText()
{
  m_btnToggle->setToolTip(tr("Search"));
  m_btnNext->setToolTip(tr("Find next"));
  m_btnPrev->setToolTip(tr("Find previous"));
  m_searchLine->setPlaceholderText(tr("Find in logs"));
}

void SearchWidget::next()
{
  Q_EMIT findNext(m_searchLine->text());
}

void SearchWidget::previous()
{
  Q_EMIT findPrevious(m_searchLine->text());
}
