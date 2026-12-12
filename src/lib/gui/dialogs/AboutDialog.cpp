/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2024 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AboutDialog.h"
#include "ui_AboutDialog.h"

#include "common/Constants.h"
#include "common/Settings.h"
#include "common/VersionInfo.h"

#include <QClipboard>
#include <QPushButton>

namespace {

const auto kUrlDeskflow = QStringLiteral("https://github.com/deskflow/deskflow");
const auto kUrlBreezeIcons = QStringLiteral("https://develop.kde.org/frameworks/breeze-icons/");
const auto kUrlLicense = QStringLiteral("https://www.gnu.org/licenses/old-licenses/gpl-2.0.html");

QString link(const QString &url, const QString &text)
{
  return QStringLiteral("<a href=\"%1\">%2</a>").arg(url, text);
}

} // namespace

AboutDialog::AboutDialog(QWidget *parent) : QDialog(parent), ui{std::make_unique<Ui::AboutDialog>()}
{
  ui->setupUi(this);

  constexpr int kIconSize = 56;
  constexpr int kTextWidth = 400;
  ui->lblIcon->setPixmap(QIcon::fromTheme(kRevFqdnName).pixmap(QSize(kIconSize, kIconSize), devicePixelRatioF()));
  ui->lblVersion->setText(tr("Version %1").arg(kDisplayVersion));
  ui->lblDescription->setText(kAppDescription);
  ui->linkContributors->setText(tr("Based on %1, with icons from %2. Free software under the %3.")
                                    .arg(
                                        link(kUrlDeskflow, QStringLiteral("Deskflow")),
                                        link(kUrlBreezeIcons, QStringLiteral("KDE Breeze")),
                                        link(kUrlLicense, tr("GNU GPL version 2"))
                                    ));
  ui->lblCopyright->setText(kCopyright);
  //: %1 is a list of names
  ui->lblImportantDevs->setText(tr("Built on the work of %1 and many others.").arg(s_awesomeDevs.join(", ")));
  ui->linkContributors->setFixedWidth(kTextWidth);
  ui->lblImportantDevs->setFixedWidth(kTextWidth);
  layout()->setSizeConstraint(QLayout::SetFixedSize);

  connect(ui->btnCopyVersion, &QPushButton::clicked, this, &AboutDialog::copyVersionText);
  auto *close = ui->buttonBox->button(QDialogButtonBox::Close);
  close->setDefault(true);
  close->setFocus();
  connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void AboutDialog::copyVersionText() const
{
  QString infoString = QStringLiteral("%1: %2 (%3)\nQt: %4\nSystem: %5")
                           .arg(kAppName, kVersion, kVersionGitSha, qVersion(), QSysInfo::prettyProductName());
  infoString.append(
      kUpdateBuild ? QStringLiteral("\nCI build: %1 (%2)").arg(kUpdateBuild).arg(kUpdateCommit)
                   : QStringLiteral("\nBuild: dev")
  );
  if (Settings::isPortableMode()) {
    infoString.append(QStringLiteral("\nPortable Mode"));
  }
#ifdef Q_OS_LINUX
  infoString.append(QStringLiteral("\nSession: %1 (%2)")
                        .arg(qEnvironmentVariable("XDG_CURRENT_DESKTOP"), qEnvironmentVariable("XDG_SESSION_TYPE")));
#endif
  QGuiApplication::clipboard()->setText(infoString);
  ui->btnCopyVersion->setText(tr("Copied"));
}

AboutDialog::~AboutDialog() = default;
