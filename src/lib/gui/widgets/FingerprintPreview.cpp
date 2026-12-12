/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "FingerprintPreview.h"

#include "gui/StyleUtils.h"
#include "gui/Theme.h"
#include "net/SecureUtils.h"

#include <QDebug>
#include <QLabel>
#include <QVBoxLayout>

using namespace deskflow::gui;

FingerprintPreview::FingerprintPreview(QWidget *parent, const Fingerprint &fingerprint, const QString &title)
    : QWidget(parent)
{
  theme::setRole(this, QStringLiteral("card"));
  setAttribute(Qt::WA_StyledBackground);

  auto *box = new QVBoxLayout(this);
  box->setContentsMargins(18, 14, 18, 16);
  box->setSpacing(10);
  auto *heading = new QLabel(title, this);
  heading->setAlignment(Qt::AlignHCenter);
  theme::setRole(heading, QStringLiteral("section"));
  box->addWidget(heading);

  if (fingerprint.type != QCryptographicHash::Sha256) {
    qWarning() << "cannot render fingerprint, unsupported type:" << Fingerprint::typeToString(fingerprint.type);
    box->addWidget(new QLabel(tr("This fingerprint cannot be shown"), this));
    return;
  }

  const auto addText = [&](const QString &text, const QString &role) {
    auto *label = new QLabel(text, this);
    label->setAlignment(Qt::AlignCenter);
    label->setTextFormat(Qt::PlainText);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setFont(fixedFont());
    theme::setRole(label, role);
    box->addWidget(label);
  };
  addText(deskflow::generateFingerprintArt(fingerprint.data), {});
  addText(deskflow::formatSSLFingerprintColumns(fingerprint.data), QStringLiteral("muted"));
}
