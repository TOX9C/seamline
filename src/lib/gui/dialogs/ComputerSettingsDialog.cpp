/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerSettingsDialog.h"
#include "ui_ComputerSettingsDialog.h"

#include "gui/config/Computer.h"
#include "gui/config/ComputerList.h"
#include "validators/AliasValidator.h"
#include "validators/ComputerLineNameValidator.h"
#include "validators/ValidationError.h"

#include <QMessageBox>

#include <common/Settings.h>

using enum ComputerConfig::SwitchCorner;
using enum ComputerConfig::Fix;

namespace {
// macOS and Windows number displays from 1; a desk rarely has more than this
constexpr int kDisplayChoices = 8;
} // namespace

ComputerSettingsDialog::~ComputerSettingsDialog() = default;

ComputerSettingsDialog::ComputerSettingsDialog(QWidget *parent, Computer *computer, ComputerList *computers)
    : QDialog(parent, Qt::WindowTitleHint | Qt::WindowSystemMenuHint),
      ui{std::make_unique<Ui::ComputerSettingsDialog>()},
      m_computer(computer),
      m_computers(computers)
{

  ui->setupUi(this);
  ui->buttonBox->button(QDialogButtonBox::Save)->setDefault(true);
  ui->btnAddAlias->setAutoDefault(false);
  ui->btnRemoveAlias->setAutoDefault(false);

  ui->comboDisplay->addItem(tr("Whole computer"), Computer::kWholeComputer);
  for (int display = 1; display <= kDisplayChoices; ++display) {
    ui->comboDisplay->addItem(tr("Display %1").arg(display), display);
  }
  ui->comboDisplay->setCurrentIndex(ui->comboDisplay->findData(m_computer->display()));
  // the server routes to displays of its clients only
  ui->comboDisplay->setEnabled(!m_computer->isServer());

  ui->lineNameEdit->setText(m_computer->name());

  const auto valNameError = new validators::ValidationError(this, ui->lblNameError);
  const auto valName =
      new validators::ComputerLineNameValidator(ui->lineNameEdit, valNameError, computers, computer, [this] {
        return ui->comboDisplay->currentData().toInt();
      });
  ui->lineNameEdit->setValidator(valName);

  const auto valAliasError = new validators::ValidationError(this, ui->lblAliasError);
  const auto valAlias = new validators::AliasValidator(ui->lineAddAlias, valAliasError);
  ui->lineAddAlias->setValidator(valAlias);

  showComputerSettings(*m_computer);

  connect(ui->buttonBox, &QDialogButtonBox::accepted, this, &ComputerSettingsDialog::accept);
  connect(ui->buttonBox, &QDialogButtonBox::rejected, this, &ComputerSettingsDialog::reject);
  connect(ui->btnAddAlias, &QPushButton::clicked, this, &ComputerSettingsDialog::addAlias);
  connect(ui->btnRemoveAlias, &QPushButton::clicked, this, &ComputerSettingsDialog::removeAlias);
  connect(ui->lineAddAlias, &QLineEdit::textChanged, this, &ComputerSettingsDialog::checkNewAliasName);
  connect(ui->listAliases, &QListWidget::itemSelectionChanged, this, &ComputerSettingsDialog::aliasSelected);
  connect(ui->lineNameEdit, &QLineEdit::textEdited, this, &ComputerSettingsDialog::nameChanged);
  connect(ui->comboDisplay, &QComboBox::currentIndexChanged, this, &ComputerSettingsDialog::revalidateName);
}

void ComputerSettingsDialog::showComputerSettings(const Computer &computer)
{
  ui->listAliases->clear();
  for (const auto &alias : computer.aliases())
    new QListWidgetItem(alias, ui->listAliases);

  ui->comboShift->setCurrentIndex(computer.modifier(static_cast<int>(KeyboardModifier::Shift)));
  ui->comboCtrl->setCurrentIndex(computer.modifier(static_cast<int>(KeyboardModifier::Ctrl)));
  ui->comboAlt->setCurrentIndex(computer.modifier(static_cast<int>(KeyboardModifier::Alt)));
  ui->comboMeta->setCurrentIndex(computer.modifier(static_cast<int>(KeyboardModifier::Meta)));
  ui->comboSuper->setCurrentIndex(computer.modifier(static_cast<int>(KeyboardModifier::Super)));
  ui->comboAltGr->setCurrentIndex(computer.modifier(static_cast<int>(KeyboardModifier::AltGr)));

  ui->chkDeadTopLeft->setChecked(computer.switchCorner(static_cast<int>(TopLeft)));
  ui->chkDeadTopRight->setChecked(computer.switchCorner(static_cast<int>(TopRight)));
  ui->chkDeadBottomLeft->setChecked(computer.switchCorner(static_cast<int>(BottomLeft)));
  ui->chkDeadBottomRight->setChecked(computer.switchCorner(static_cast<int>(BottomRight)));
  ui->sbSwitchCornerSize->setValue(computer.switchCornerSize());

  ui->chkWeakX11Focus->setChecked(Settings::value(Settings::Computer::WeakX11Focus.arg(computer.name())).toBool());

  ui->chkFixCapsLock->setChecked(computer.fix(CapsLock));
  ui->chkFixNumLock->setChecked(computer.fix(NumLock));
  ui->chkFixScrollLock->setChecked(computer.fix(ScrollLock));
  ui->chkFixXTest->setChecked(computer.fix(XTest));
}

void ComputerSettingsDialog::nameChanged(const QString &name)
{
  // a tile named after a computer in the layout stands for that computer, so show its settings,
  // and once the name stops matching, show this tile's own settings again
  if (m_computers == nullptr) {
    return;
  }
  const auto *existing = m_computers->findComputer(name, m_computer);
  if (existing == m_sharingWith) {
    return;
  }
  m_sharingWith = existing;
  showComputerSettings(existing != nullptr ? *existing : *m_computer);
}

void ComputerSettingsDialog::revalidateName() const
{
  auto name = ui->lineNameEdit->text();
  int position = 0;
  ui->lineNameEdit->validator()->validate(name, position);
}

void ComputerSettingsDialog::accept()
{
  if (ui->lineNameEdit->text().isEmpty()) {
    QMessageBox::warning(
        this, tr("Computer name is empty"),
        tr("The computer name cannot be empty. "
           "Please either fill in a name or cancel the dialog.")
    );
    return;
  }
  if (!ui->lblNameError->text().isEmpty()) {
    return;
  }

  m_computer->setName(ui->lineNameEdit->text());
  m_computer->setDisplay(ui->comboDisplay->currentData().toInt());

  m_computer->aliases().clear();

  for (int i = 0; i < ui->listAliases->count(); i++) {
    QString alias(ui->listAliases->item(i)->text());
    if (alias == ui->lineNameEdit->text()) {
      QMessageBox::warning(
          this, tr("Computer name matches alias"),
          tr("The computer name cannot be the same as an alias. "
             "Please either remove the alias or change the computer name.")
      );
      return;
    }
    if (!m_computer->aliases().contains(alias))
      m_computer->addAlias(alias);
  }

  m_computer->setModifier(KeyboardModifier::Shift, ui->comboShift->currentIndex());
  m_computer->setModifier(KeyboardModifier::Ctrl, ui->comboCtrl->currentIndex());
  m_computer->setModifier(KeyboardModifier::Alt, ui->comboAlt->currentIndex());
  m_computer->setModifier(KeyboardModifier::Meta, ui->comboMeta->currentIndex());
  m_computer->setModifier(KeyboardModifier::Super, ui->comboSuper->currentIndex());
  m_computer->setModifier(KeyboardModifier::AltGr, ui->comboAltGr->currentIndex());

  m_computer->setSwitchCorner(TopLeft, ui->chkDeadTopLeft->isChecked());
  m_computer->setSwitchCorner(TopRight, ui->chkDeadTopRight->isChecked());
  m_computer->setSwitchCorner(BottomLeft, ui->chkDeadBottomLeft->isChecked());
  m_computer->setSwitchCorner(BottomRight, ui->chkDeadBottomRight->isChecked());
  m_computer->setSwitchCornerSize(ui->sbSwitchCornerSize->value());

  m_computer->setFix(CapsLock, ui->chkFixCapsLock->isChecked());
  m_computer->setFix(NumLock, ui->chkFixNumLock->isChecked());
  m_computer->setFix(ScrollLock, ui->chkFixScrollLock->isChecked());
  m_computer->setFix(XTest, ui->chkFixXTest->isChecked());

  Settings::setValue(Settings::Computer::WeakX11Focus.arg(m_computer->name()), ui->chkWeakX11Focus->isChecked());

  if (m_computers != nullptr) {
    m_computers->shareComputerSettings(*m_computer);
  }

  QDialog::accept();
}

void ComputerSettingsDialog::addAlias()
{
  if (!ui->lineAddAlias->text().isEmpty() &&
      ui->listAliases->findItems(ui->lineAddAlias->text(), Qt::MatchFixedString).isEmpty()) {
    new QListWidgetItem(ui->lineAddAlias->text(), ui->listAliases);
    ui->lineAddAlias->clear();
  }
}

void ComputerSettingsDialog::removeAlias() const
{
  QList<QListWidgetItem *> items = ui->listAliases->selectedItems();
  qDeleteAll(items);
}

void ComputerSettingsDialog::checkNewAliasName(const QString &text)
{
  ui->btnAddAlias->setEnabled(!text.isEmpty() && ui->lblAliasError->text().isEmpty());
}

void ComputerSettingsDialog::aliasSelected()
{
  ui->btnRemoveAlias->setEnabled(!ui->listAliases->selectedItems().isEmpty());
}
