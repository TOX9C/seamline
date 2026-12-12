/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "FingerprintDialog.h"

#include "gui/Theme.h"
#include "widgets/FingerprintPreview.h"

#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

using namespace deskflow::gui;

FingerprintDialog::FingerprintDialog(
    QWidget *parent, const Fingerprint &localFingerprint, FingerprintDialogMode mode,
    const Fingerprint &remoteFingerprint
)
    : QDialog(parent)
{
  const bool compare = mode != FingerprintDialogMode::Local;

  auto *heading = new QLabel(this);
  heading->setObjectName("heading");
  auto *advice = new QLabel(this);
  advice->setWordWrap(true);
  theme::setRole(advice, QStringLiteral("muted"));

  auto *previews = new QHBoxLayout;
  previews->setSpacing(12);
  previews->addWidget(new FingerprintPreview(this, localFingerprint, tr("This computer")));
  if (compare)
    previews->addWidget(new FingerprintPreview(this, remoteFingerprint, tr("Other computer")));

  auto *buttons = new QDialogButtonBox(this);
  connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

  if (compare) {
    const bool server = mode == FingerprintDialogMode::Server;
    setWindowTitle(server ? tr("New computer") : tr("New connection"));
    heading->setText(server ? tr("Allow this computer to connect?") : tr("Connect to this computer?"));
    advice->setText(tr(
        "Look at the same window on the other computer. Both fingerprints have to be the same there. If they differ, "
        "someone may be between the two computers."
    ));
    buttons->addButton(server ? tr("They match, allow") : tr("They match, connect"), QDialogButtonBox::AcceptRole);
    auto *refuse = buttons->addButton(tr("Don’t connect"), QDialogButtonBox::RejectRole);
    // the safe answer is the one a stray Enter gives
    refuse->setDefault(true);
    refuse->setFocus();
  } else {
    setWindowTitle(tr("Security"));
    heading->setText(tr("Fingerprint"));
    advice->setText(
        tr("Your other computer shows this when it connects for the first time. It has to look the same there.")
    );
    buttons->addButton(QDialogButtonBox::Close);
  }

  auto *box = new QVBoxLayout(this);
  box->setContentsMargins(22, 18, 22, 20);
  box->setSpacing(14);
  box->setSizeConstraint(QLayout::SetFixedSize);
  box->addStrut(400);
  box->addWidget(heading);
  box->addWidget(advice);
  box->addLayout(previews);
  box->addWidget(buttons);
}
