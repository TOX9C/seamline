/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "QuickDialogs.h"
#include "gui/config/ServerConfig.h"
#include "gui/widgets/QuickPanel.h"

#include "gui/update/Updater.h"
#include <QCoreApplication>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

#include <algorithm>

namespace deskflow::gui {
namespace {
QLabel *label(const QString &text)
{
  auto *result = new QLabel(text);
  result->setTextFormat(Qt::PlainText);
  result->setWordWrap(true);
  return result;
}

QVBoxLayout *prepare(QDialog &dialog, const QString &title)
{
  dialog.setObjectName("quickDialog");
  dialog.setWindowTitle(title);
  QuickPanel::styleDialog(&dialog);
  auto *box = new QVBoxLayout(&dialog);
  box->setContentsMargins(24, 20, 24, 20);
  box->setSpacing(14);
  dialog.setMinimumWidth(430);
  auto *heading = label(title);
  heading->setObjectName("heading");
  box->addWidget(heading);
  return box;
}

QDialogButtonBox *actions(QDialog &dialog, bool edit)
{
  auto *buttons = new QDialogButtonBox(&dialog);
  if (edit)
    buttons->setStandardButtons(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
  else
    buttons->setStandardButtons(QDialogButtonBox::Close);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  dialog.layout()->addWidget(buttons);
  return buttons;
}
} // namespace

LayoutResult chooseDisplayLayout(QWidget *parent, ServerConfig &config)
{
  auto preview = config;
  if (!preview.splitPeerDisplays(false))
    return LayoutResult::Advanced;
  const auto &tiles = std::as_const(preview).computers();
  const auto peer = std::ranges::find_if(tiles, [](const Computer &tile) {
    return tile.display() == 1 && !tile.isServer() && !tile.isNull();
  });
  if (peer == tiles.end())
    return LayoutResult::Advanced;
  QDialog dialog(parent);
  auto *box = prepare(dialog, QCoreApplication::translate("QuickDialogs", "Display layout"));
  box->addWidget(label(
      QCoreApplication::translate("QuickDialogs", "Use both displays of %1, one on each side of this computer.")
          .arg(peer->name())
  ));
  auto *picture = new QLabel;
  picture->setAlignment(Qt::AlignCenter);
  box->addWidget(picture);
  auto *edges = new QHBoxLayout;
  auto *left = label({});
  auto *right = label({});
  for (auto *item : {left, label(QCoreApplication::translate("QuickDialogs", "This PC")), right}) {
    item->setAlignment(Qt::AlignCenter);
    edges->addWidget(item, 1);
  }
  box->addLayout(edges);
  auto *swap = new QPushButton(QCoreApplication::translate("QuickDialogs", "Swap sides"));
  box->addWidget(swap);
  box->addWidget(label(
      QCoreApplication::translate(
          "QuickDialogs",
          "Display 1 is the leftmost screen in the other computer’s display settings. Saving restarts sharing."
      )
  ));
  auto *buttons = actions(dialog, true);
  auto *advanced =
      buttons->addButton(QCoreApplication::translate("QuickDialogs", "Full grid…"), QDialogButtonBox::ActionRole);
  QObject::connect(advanced, &QPushButton::clicked, &dialog, [&] { dialog.done(2); });
  auto reversed = config;
  if (!reversed.splitPeerDisplays(true))
    return LayoutResult::Advanced;
  bool swapped = reversed == config;
  auto redraw = [&] {
    picture->setPixmap(QuickPanel::screens(3, 1, swapped ? 2 : 0));
    left->setText(QCoreApplication::translate("QuickDialogs", "Display %1").arg(swapped ? 2 : 1));
    right->setText(QCoreApplication::translate("QuickDialogs", "Display %1").arg(swapped ? 1 : 2));
    buttons->button(QDialogButtonBox::Save)
        ->setEnabled(Settings::isWritable() && !((swapped ? reversed : preview) == config));
  };
  QObject::connect(swap, &QPushButton::clicked, &dialog, [&] {
    swapped = !swapped;
    redraw();
  });
  redraw();
  const auto result = dialog.exec();
  if (result == 2)
    return LayoutResult::Advanced;
  if (result != QDialog::Accepted || !Settings::isWritable())
    return LayoutResult::Unchanged;
  if (!config.splitPeerDisplays(swapped))
    return LayoutResult::Unchanged;
  return LayoutResult::Changed;
}

bool showPreferences(QWidget *parent)
{
  QDialog dialog(parent);
  auto *box = prepare(dialog, QCoreApplication::translate("QuickDialogs", "Preferences"));
  auto *row = new QHBoxLayout;
  row->addWidget(label(QCoreApplication::translate("QuickDialogs", "Appearance")));
  auto *theme = new QComboBox;
  theme->setAccessibleName(QCoreApplication::translate("QuickDialogs", "Appearance"));
  theme->addItem(QCoreApplication::translate("QuickDialogs", "System"), "system");
  theme->addItem(QCoreApplication::translate("QuickDialogs", "Light"), "light");
  theme->addItem(QCoreApplication::translate("QuickDialogs", "Dark"), "dark");
  theme->setCurrentIndex(std::max(0, theme->findData(Settings::value(Settings::Gui::Appearance))));
  theme->setEnabled(Settings::isWritable());
  row->addStretch();
  row->addWidget(theme);
  box->addLayout(row);
  auto check = [box](const QString &key, const QString &text) {
    auto *option = new QCheckBox(text);
    option->setChecked(Settings::value(key).toBool());
    option->setEnabled(Settings::isWritable());
    box->addWidget(option);
    return option;
  };
  auto *background =
      check(Settings::Gui::Autohide, QCoreApplication::translate("QuickDialogs", "Start with the window hidden"));
  auto *keep = check(
      Settings::Gui::CloseToTray, QCoreApplication::translate("QuickDialogs", "Keep running when the window closes")
  );
  auto *updates =
      check(Settings::Gui::AutoUpdateCheck, QCoreApplication::translate("QuickDialogs", "Check for updates on launch"));
  updates->setVisible(update::Updater::supported());
  auto *buttons = actions(dialog, true);
  buttons->button(QDialogButtonBox::Save)->setEnabled(Settings::isWritable());
  auto *advanced =
      buttons->addButton(QCoreApplication::translate("QuickDialogs", "Advanced…"), QDialogButtonBox::ActionRole);
  QObject::connect(advanced, &QPushButton::clicked, &dialog, [&] { dialog.done(2); });
  int result = dialog.exec();
  if (result == QDialog::Accepted && Settings::isWritable()) {
    Settings::setValue(Settings::Gui::Appearance, theme->currentData());
    Settings::setValue(Settings::Gui::Autohide, background->isChecked());
    Settings::setValue(Settings::Gui::CloseToTray, keep->isChecked());
    Settings::setValue(Settings::Gui::AutoUpdateCheck, updates->isChecked());
    Settings::save(false);
    QuickPanel::applyAppearance();
  }
  return result == 2;
}

bool editGameRules(QWidget *parent)
{
  QDialog dialog(parent);
  auto *box = prepare(dialog, QCoreApplication::translate("QuickDialogs", "Game Lock"));
  box->addWidget(label(
      QCoreApplication::translate(
          "QuickDialogs",
          "Full-screen and borderless apps keep the cursor here. Choose Always to lock even in a window, or Never to "
          "let the cursor leave."
      )
  ));
  const auto never = Settings::value(Settings::Server::GameLockNever).toStringList();
  const auto always = Settings::value(Settings::Server::GameLockAlways).toStringList();
  auto *area = new QScrollArea;
  area->setWidgetResizable(true);
  area->setFrameShape(QFrame::NoFrame);
  auto *content = new QWidget;
  content->setObjectName("rules");

  auto *rows = new QVBoxLayout(content);
  rows->setAlignment(Qt::AlignTop);
  area->setWidget(content);
  box->addWidget(area);
  QList<QComboBox *> editors;
  auto add = [&](const QString &name, int index) {
    if (name.isEmpty())
      return;
    for (auto *editor : std::as_const(editors)) {
      if (editor->property("executable").toString().compare(name, Qt::CaseInsensitive) == 0) {
        area->ensureWidgetVisible(editor);
        editor->setFocus();
        return;
      }
    }
    auto *row = new QHBoxLayout;
    auto *title = label(name);
    title->setToolTip(name);
    row->addWidget(title, 1);
    auto *rule = new QComboBox;
    rule->setAccessibleName(name);
    rule->setProperty("executable", name);
    rule->addItems(
        {QCoreApplication::translate("QuickDialogs", "Full screen"),
         QCoreApplication::translate("QuickDialogs", "Always"), QCoreApplication::translate("QuickDialogs", "Never")}
    );
    rule->setCurrentIndex(index);
    rule->setEnabled(Settings::isWritable());
    editors.append(rule);
    row->addWidget(rule);
    rows->addLayout(row);
  };
  for (const auto &name : never)
    add(name, 2);
  for (const auto &name : always)
    add(name, 1);
  area->setMinimumHeight(std::clamp(24 + static_cast<int>(editors.size()) * 39, 165, 335));
  auto *buttons = actions(dialog, true);
  buttons->button(QDialogButtonBox::Save)->setEnabled(Settings::isWritable());
  auto *browse =
      buttons->addButton(QCoreApplication::translate("QuickDialogs", "Add app…"), QDialogButtonBox::ActionRole);
  browse->setEnabled(Settings::isWritable());
  QObject::connect(browse, &QPushButton::clicked, &dialog, [&] {
    const auto path = QFileDialog::getOpenFileName(
        &dialog, QCoreApplication::translate("QuickDialogs", "Choose a Windows app"), {},
        QCoreApplication::translate("QuickDialogs", "Applications (*.exe)")
    );
    if (path.isEmpty())
      return;
    add(QFileInfo(path).fileName(), 1);
  });
  if (dialog.exec() != QDialog::Accepted || !Settings::isWritable())
    return false;
  QStringList nextNever, nextAlways;
  for (auto *rule : std::as_const(editors)) {
    if (rule->currentIndex() == 2)
      nextNever.append(rule->property("executable").toString());
    if (rule->currentIndex() == 1)
      nextAlways.append(rule->property("executable").toString());
  }
  if (never == nextNever && always == nextAlways)
    return false;
  Settings::setValue(Settings::Server::GameLockNever, nextNever);
  Settings::setValue(Settings::Server::GameLockAlways, nextAlways);
  return true;
}
} // namespace deskflow::gui
