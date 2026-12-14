/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "QuickDialogs.h"
#include "gui/Theme.h"
#include "gui/config/ServerConfig.h"
#include "gui/update/Updater.h"
#include "gui/widgets/QuickPanel.h"
#include "gui/widgets/Symbols.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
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
  auto *box = new QVBoxLayout(&dialog);
  box->setContentsMargins(22, 18, 22, 20);
  box->setSpacing(14);
  box->addStrut(400);
  auto *heading = label(title);
  heading->setObjectName("heading");
  box->addWidget(heading);
  return box;
}

QLabel *mutedLabel(const QString &text)
{
  auto *result = label(text);
  theme::setRole(result, QStringLiteral("muted"));
  return result;
}

//! A raised group of rows, like the ones in the main window
QVBoxLayout *addCard(QVBoxLayout *box)
{
  auto *card = new QWidget;
  theme::setRole(card, QStringLiteral("card"));
  card->setAttribute(Qt::WA_StyledBackground);
  auto *rows = new QVBoxLayout(card);
  rows->setContentsMargins(14, 12, 14, 12);
  rows->setSpacing(10);
  box->addWidget(card);
  return rows;
}

struct Screen
{
  QString name;
  QString computer;
  bool here = false;
};

//! The screens side by side as they stand on the desk, each with its name on it
QPixmap drawScreens(const QList<Screen> &screens, const QFont &font)
{
  constexpr int kWidth = 400;
  constexpr int kHeight = 96;
  constexpr int kGap = 8;
  constexpr int kPixmapRatio = 3;
  QPixmap pixmap(QSize(kWidth, kHeight) * kPixmapRatio);
  pixmap.setDevicePixelRatio(kPixmapRatio);
  pixmap.fill(Qt::transparent);
  QPainter painter(&pixmap);
  painter.setRenderHint(QPainter::Antialiasing);
  auto strong = font;
  strong.setWeight(QFont::DemiBold);
  auto small = font;
  small.setPixelSize(12);
  const qreal width = (kWidth - kGap * (screens.size() - 1.)) / static_cast<qreal>(screens.size());
  qreal x = 0;
  for (const auto &screen : screens) {
    const QRectF tile(x + .5, .5, width - 1, kHeight - 1);
    painter.setPen(QPen(theme::color(screen.here ? "@primary" : "@line"), 1));
    painter.setBrush(theme::color(screen.here ? "@primary" : "@card"));
    painter.drawRoundedRect(tile, 9, 9);
    const auto text = tile.adjusted(8, 0, -8, 0);
    const auto write = [&](const QFont &face, const QColor &color, qreal top, const QString &words) {
      painter.setFont(face);
      painter.setPen(color);
      painter.drawText(
          QRectF(text.left(), top, text.width(), 20), Qt::AlignCenter,
          QFontMetrics(face).elidedText(words, Qt::ElideMiddle, static_cast<int>(text.width()))
      );
    };
    write(strong, screen.here ? Qt::white : theme::color("@ink"), 28, screen.name);
    write(small, screen.here ? Qt::white : theme::color("@muted"), 48, screen.computer);
    x += width + kGap;
  }
  return pixmap;
}

#ifdef Q_OS_MACOS
QWidget *mouseGestureGuide()
{
  auto *guide = new QWidget;
  auto *grid = new QGridLayout(guide);
  grid->setContentsMargins(0, 0, 0, 0);
  grid->setHorizontalSpacing(14);
  grid->setVerticalSpacing(6);
  grid->setColumnStretch(1, 1);
  grid->setColumnStretch(2, 1);
  const auto heading = [grid](int column, const QString &text) {
    auto *header = label(text);
    theme::setRole(header, "section");
    grid->addWidget(header, 0, column);
  };
  heading(1, QCoreApplication::translate("QuickDialogs", "Back button"));
  heading(2, QCoreApplication::translate("QuickDialogs", "Forward button"));
  const auto gesture = [grid](const QString &trigger, const QString &back, const QString &forward) {
    const int row = grid->rowCount();
    grid->addWidget(mutedLabel(trigger), row, 0);
    grid->addWidget(label(back), row, 1);
    grid->addWidget(label(forward), row, 2);
  };
  gesture(
      QCoreApplication::translate("QuickDialogs", "Click"), QCoreApplication::translate("QuickDialogs", "Look Up"),
      QCoreApplication::translate("QuickDialogs", "Zoom in")
  );
  gesture(
      QCoreApplication::translate("QuickDialogs", "Drag ← →"),
      QCoreApplication::translate("QuickDialogs", "Switch desktops"),
      QCoreApplication::translate("QuickDialogs", "Back / Forward")
  );
  gesture(
      QCoreApplication::translate("QuickDialogs", "Drag ↑"),
      QCoreApplication::translate("QuickDialogs", "Mission Control"),
      QCoreApplication::translate("QuickDialogs", "Scroll down")
  );
  gesture(
      QCoreApplication::translate("QuickDialogs", "Drag ↓"), QCoreApplication::translate("QuickDialogs", "App Exposé"),
      QCoreApplication::translate("QuickDialogs", "Scroll up")
  );
  gesture(
      QCoreApplication::translate("QuickDialogs", "Wheel ↑"), QCoreApplication::translate("QuickDialogs", "Show Apps"),
      QCoreApplication::translate("QuickDialogs", "Zoom in")
  );
  gesture(
      QCoreApplication::translate("QuickDialogs", "Wheel ↓"),
      QCoreApplication::translate("QuickDialogs", "Show Desktop"),
      QCoreApplication::translate("QuickDialogs", "Zoom out")
  );
  return guide;
}
#endif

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
  const auto peerName = peer->name();
  QDialog dialog(parent);
  auto *box = prepare(dialog, QCoreApplication::translate("QuickDialogs", "Display layout"));
  box->addWidget(mutedLabel(
      QCoreApplication::translate("QuickDialogs", "Match this to your desk: one display of %1 on each side.")
          .arg(peerName)
  ));
  auto *picture = new QLabel;
  picture->setAlignment(Qt::AlignCenter);
  box->addWidget(picture);
  auto *swap = new QPushButton(QCoreApplication::translate("QuickDialogs", "Swap sides"));
  box->addWidget(swap, 0, Qt::AlignHCenter);
  box->addWidget(mutedLabel(
      QCoreApplication::translate(
          "QuickDialogs", "Display 1 is the leftmost one in %1’s own display settings. Saving restarts sharing."
      )
          .arg(peerName)
  ));
  auto *buttons = actions(dialog, true);
  auto *advanced =
      buttons->addButton(QCoreApplication::translate("QuickDialogs", "Advanced…"), QDialogButtonBox::ActionRole);
  QObject::connect(advanced, &QPushButton::clicked, &dialog, [&] { dialog.done(2); });
  auto reversed = config;
  if (!reversed.splitPeerDisplays(true))
    return LayoutResult::Advanced;
  bool swapped = reversed == config;
  auto redraw = [&] {
    const auto display = [&peerName](int number) {
      return Screen{QCoreApplication::translate("QuickDialogs", "Display %1").arg(number), peerName};
    };
    const Screen here{
        QCoreApplication::translate("QuickDialogs", "This computer"),
        Settings::value(Settings::Core::ComputerName).toString(), true
    };
    const QList<Screen> screens{display(swapped ? 2 : 1), here, display(swapped ? 1 : 2)};
    picture->setPixmap(drawScreens(screens, dialog.font()));
    picture->setAccessibleName(QStringLiteral("%1, %2, %3").arg(screens[0].name, screens[1].name, screens[2].name));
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

PreferencesResult showPreferences(QWidget *parent)
{
  QDialog dialog(parent);
  auto *box = prepare(dialog, QCoreApplication::translate("QuickDialogs", "Preferences"));
  auto *card = addCard(box);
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
  card->addLayout(row);
  auto check = [](QVBoxLayout *group, const QString &key, const QString &text) {
    auto *option = new QCheckBox(text);
    option->setChecked(Settings::value(key).toBool());
    option->setEnabled(Settings::isWritable());
    group->addWidget(option);
    return option;
  };
  auto *background =
      check(card, Settings::Gui::Autohide, QCoreApplication::translate("QuickDialogs", "Start in the background"));
  auto *keep = check(
      card, Settings::Gui::CloseToTray,
      QCoreApplication::translate("QuickDialogs", "Keep running when the window closes")
  );
  auto *updates = check(
      card, Settings::Gui::AutoUpdateCheck,
      QCoreApplication::translate("QuickDialogs", "Check for updates when Seamline starts")
  );
  updates->setVisible(update::Updater::supported());
#ifdef Q_OS_MACOS
  QDoubleSpinBox *speed = nullptr;
  QCheckBox *smooth = nullptr;
  QCheckBox *gestures = nullptr;
  if (Settings::value(Settings::Core::CoreMode).value<Settings::CoreMode>() == Settings::CoreMode::Client) {
    auto *mouse = addCard(box);
    auto *title = label(QCoreApplication::translate("QuickDialogs", "Shared mouse"));
    theme::setRole(title, "section");
    mouse->addWidget(title);
    auto *speedRow = new QHBoxLayout;
    const auto name = QCoreApplication::translate("QuickDialogs", "Scroll speed");
    speedRow->addWidget(label(name));
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setAccessibleName(name);
    slider->setRange(1, 100);
    speed = new QDoubleSpinBox;
    speed->setAccessibleName(name);
    speed->setObjectName("scrollSpeed");
    speed->setRange(0.1, 10.0);
    speed->setSingleStep(0.1);
    speed->setSuffix(QStringLiteral("×"));
    speed->setValue(Settings::value(Settings::Client::YScrollScale).toDouble());
    slider->setValue(qRound(speed->value() * 10));
    slider->setEnabled(Settings::isWritable());
    speed->setEnabled(Settings::isWritable());
    QObject::connect(slider, &QSlider::valueChanged, speed, [speed](int value) { speed->setValue(value / 10.0); });
    QObject::connect(speed, &QDoubleSpinBox::valueChanged, slider, [slider](double value) {
      const QSignalBlocker block(slider);
      slider->setValue(qRound(value * 10));
    });
    speedRow->addWidget(slider, 1);
    speedRow->addWidget(speed);
    mouse->addLayout(speedRow);
    smooth =
        check(mouse, Settings::Client::SmoothScroll, QCoreApplication::translate("QuickDialogs", "Smooth scrolling"));
    gestures = check(
        mouse, Settings::Client::MouseGestures,
        QCoreApplication::translate("QuickDialogs", "Use side buttons for trackpad shortcuts")
    );
    smooth->setObjectName("smoothScroll");
    gestures->setObjectName("mouseGestures");
    auto *guide = mouseGestureGuide();
    guide->setEnabled(gestures->isChecked());
    QObject::connect(gestures, &QCheckBox::toggled, guide, &QWidget::setEnabled);
    mouse->addWidget(guide);
    mouse->addWidget(
        mutedLabel(QCoreApplication::translate("QuickDialogs", "Saving mouse changes briefly reconnects sharing."))
    );
  }
#endif
  auto *buttons = actions(dialog, true);
  buttons->button(QDialogButtonBox::Save)->setEnabled(Settings::isWritable());
  auto *advanced =
      buttons->addButton(QCoreApplication::translate("QuickDialogs", "Advanced…"), QDialogButtonBox::ActionRole);
  QObject::connect(advanced, &QPushButton::clicked, &dialog, [&] { dialog.done(2); });
  const int result = dialog.exec();
  if (result == 2)
    return PreferencesResult::Advanced;
  if (result != QDialog::Accepted || !Settings::isWritable())
    return PreferencesResult::Close;

  auto saved = PreferencesResult::Close;
#ifdef Q_OS_MACOS
  if (speed && (speed->value() != Settings::value(Settings::Client::YScrollScale).toDouble() ||
                smooth->isChecked() != Settings::value(Settings::Client::SmoothScroll).toBool() ||
                gestures->isChecked() != Settings::value(Settings::Client::MouseGestures).toBool())) {
    Settings::setValue(Settings::Client::YScrollScale, speed->value());
    Settings::setValue(Settings::Client::SmoothScroll, smooth->isChecked());
    Settings::setValue(Settings::Client::MouseGestures, gestures->isChecked());
    saved = PreferencesResult::RestartClient;
  }
#endif
  Settings::setValue(Settings::Gui::Appearance, theme->currentData());
  Settings::setValue(Settings::Gui::Autohide, background->isChecked());
  Settings::setValue(Settings::Gui::CloseToTray, keep->isChecked());
  Settings::setValue(Settings::Gui::AutoUpdateCheck, updates->isChecked());
  Settings::save(false);
  theme::apply();
  return saved;
}

bool editGameRules(QWidget *parent)
{
  enum Rule
  {
    Always,
    Never
  };
  struct Editor
  {
    QString executable;
    QWidget *row;
    QComboBox *rule;
  };
  constexpr int kRowHeight = 40;
  constexpr int kVisibleRows = 7;

  QDialog dialog(parent);
  auto *box = prepare(dialog, QCoreApplication::translate("QuickDialogs", "Game Lock"));
  box->addWidget(mutedLabel(
      QCoreApplication::translate(
          "QuickDialogs", "The cursor stays on this computer while an app fills the screen. Add an app here to always "
                          "keep the cursor, even in a window, or to never keep it."
      )
  ));
  const auto never = Settings::value(Settings::Server::GameLockNever).toStringList();
  const auto always = Settings::value(Settings::Server::GameLockAlways).toStringList();
  const bool writable = Settings::isWritable();

  auto *rows = addCard(box);
  rows->setContentsMargins(4, 6, 4, 6);
  auto *area = new QScrollArea;
  area->setWidgetResizable(true);
  area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  auto *content = new QWidget;
  content->setObjectName("rules");
  auto *list = new QVBoxLayout(content);
  list->setContentsMargins(10, 0, 6, 0);
  list->setSpacing(0);
  list->setAlignment(Qt::AlignTop);
  auto *empty =
      mutedLabel(QCoreApplication::translate("QuickDialogs", "No apps added. Every app follows the rule above."));
  empty->setAlignment(Qt::AlignCenter);
  empty->setFixedHeight(kRowHeight);
  list->addWidget(empty);
  area->setWidget(content);
  content->setAutoFillBackground(false); // setWidget() turns it on
  area->viewport()->setAutoFillBackground(false);
  rows->addWidget(area);

  QList<Editor> editors;
  const auto refresh = [&] {
    const auto shown = std::ranges::count_if(editors, [](const Editor &item) { return !item.row->isHidden(); });
    empty->setVisible(shown == 0);
    area->setFixedHeight(std::clamp(static_cast<int>(shown), 1, kVisibleRows) * kRowHeight);
  };
  const auto add = [&](const QString &name, Rule rule) {
    if (name.isEmpty())
      return;
    for (const auto &editor : std::as_const(editors)) {
      if (editor.executable.compare(name, Qt::CaseInsensitive) == 0) {
        if (editor.row->isHidden()) {
          editor.row->show();
          editor.rule->setCurrentIndex(rule);
        }
        refresh();
        editor.rule->setFocus();
        return;
      }
    }
    auto *row = new QWidget;
    row->setFixedHeight(kRowHeight);
    auto *line = new QHBoxLayout(row);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(6);
    const auto title = QuickPanel::appName(name);
    auto *app = label(title);
    app->setWordWrap(false);
    app->setToolTip(name);
    line->addWidget(app, 1);
    auto *choice = new QComboBox;
    choice->setAccessibleName(title);
    choice->addItems(
        {QCoreApplication::translate("QuickDialogs", "Always"), QCoreApplication::translate("QuickDialogs", "Never")}
    );
    choice->setCurrentIndex(rule);
    choice->setEnabled(writable);
    line->addWidget(choice);
    auto *remove = new QPushButton;
    remove->setFlat(true);
    theme::setRole(remove, QStringLiteral("icon"));
    remove->setFixedSize(28, 28);
    remove->setIcon(QIcon(symbolPixmap(Symbol::Close, 14, "@muted")));
    remove->setIconSize({14, 14});
    remove->setAutoDefault(false);
    remove->setToolTip(QCoreApplication::translate("QuickDialogs", "Remove %1").arg(title));
    remove->setAccessibleName(remove->toolTip());
    remove->setEnabled(writable);
    QObject::connect(remove, &QPushButton::clicked, &dialog, [row, &refresh] {
      row->hide();
      refresh();
    });
    line->addWidget(remove);
    editors.append({name, row, choice});
    list->addWidget(row);
    refresh();
  };
  for (const auto &name : always)
    add(name, Always);
  for (const auto &name : never)
    add(name, Never);
  refresh();

  auto *buttons = actions(dialog, true);
  buttons->button(QDialogButtonBox::Save)->setEnabled(writable);
  auto *browse =
      buttons->addButton(QCoreApplication::translate("QuickDialogs", "Add app…"), QDialogButtonBox::ActionRole);
  browse->setEnabled(writable);
  QObject::connect(browse, &QPushButton::clicked, &dialog, [&] {
    const auto path = QFileDialog::getOpenFileName(
        &dialog, QCoreApplication::translate("QuickDialogs", "Choose a Windows app"), {},
        QCoreApplication::translate("QuickDialogs", "Applications (*.exe)")
    );
    add(QFileInfo(path).fileName(), Always);
  });
  if (dialog.exec() != QDialog::Accepted || !writable)
    return false;

  QStringList nextNever;
  QStringList nextAlways;
  for (const auto &editor : std::as_const(editors)) {
    if (!editor.row->isHidden())
      (editor.rule->currentIndex() == Never ? nextNever : nextAlways).append(editor.executable);
  }
  if (never == nextNever && always == nextAlways)
    return false;
  Settings::setValue(Settings::Server::GameLockNever, nextNever);
  Settings::setValue(Settings::Server::GameLockAlways, nextAlways);
  return true;
}
} // namespace deskflow::gui
