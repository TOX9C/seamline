/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "HelpDialog.h"
#include <common/Constants.h>
#include <gui/Theme.h>

#include <QDesktopServices>
#include <QEvent>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>

using namespace deskflow::gui;

HelpDialog::HelpDialog(QWidget *parent, const QUrl &source)
    : QDialog(parent),
      m_initialSource{source},
      m_btnBack{new QPushButton(this)},
      m_btnHome{new QPushButton(this)},
      m_browser{new QTextBrowser(this)},
      m_btnClose{new QPushButton(this)}
{
  m_btnBack->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::GoPrevious));
  m_btnBack->setShortcut(QKeySequence::Back);
  m_btnHome->setIcon(QIcon::fromTheme(QIcon::ThemeIcon::GoHome));
  for (auto *button : {m_btnBack, m_btnHome}) {
    button->setFlat(true);
    button->setAutoDefault(false);
    button->setFixedSize(32, 32);
    theme::setRole(button, QStringLiteral("icon"));
    button->hide();
  }
  m_btnClose->setDefault(true);

  updateText();

  m_browser->setMinimumSize(520, 320);
  m_browser->setOpenExternalLinks(false);
  m_browser->setOpenLinks(false);
  m_browser->document()->setDocumentMargin(14);

  if (!source.isLocalFile()) {
    QDesktopServices::openUrl(source);
  } else {
    m_browser->setSource(source);
  }

  auto *buttons = new QHBoxLayout;
  buttons->addWidget(m_btnBack);
  buttons->addWidget(m_btnHome);
  buttons->addStretch();
  buttons->addWidget(m_btnClose);
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(16, 14, 16, 16);
  layout->setSpacing(12);
  layout->addWidget(m_browser);
  layout->addLayout(buttons);
  m_btnClose->setFocus();

  connect(m_browser, &QTextBrowser::anchorClicked, this, &HelpDialog::linkClicked);
  connect(m_browser, &QTextBrowser::historyChanged, this, &HelpDialog::historyChanged);
  connect(m_btnBack, &QPushButton::clicked, m_browser, &QTextBrowser::backward);
  connect(m_btnHome, &QPushButton::clicked, m_browser, &QTextBrowser::home);
  connect(m_btnClose, &QPushButton::clicked, this, &QDialog::close);
}

void HelpDialog::changeEvent(QEvent *e)
{
  QDialog::changeEvent(e);
  if (e->type() == QEvent::LanguageChange) {
    updateText();
  }
}

void HelpDialog::updateText()
{
  setWindowTitle(tr("%1 Help").arg(kAppName));
  m_btnClose->setText(tr("Close"));
  m_btnBack->setToolTip(tr("Back"));
  m_btnHome->setToolTip(tr("Start of the help"));
}

void HelpDialog::historyChanged()
{
  m_btnBack->setVisible(m_browser->isBackwardAvailable());
  m_btnHome->setVisible(m_browser->source() != m_initialSource);
}

void HelpDialog::linkClicked(const QUrl &url)
{
  if (!url.isLocalFile())
    QDesktopServices::openUrl(url);
  else
    m_browser->setSource(url);
}
