/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "AudioControls.h"

#include "common/Settings.h"
#include "gui/Theme.h"
#ifdef Q_OS_MACOS
#include "common/MacAudioApps.h"
#endif

#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

namespace deskflow::gui {
namespace {

QSlider *addLevel(QHBoxLayout *row, const QString &name, int level)
{
  auto *slider = new QSlider(Qt::Horizontal);
  slider->setAccessibleName(name);
  slider->setRange(0, 100);
  slider->setPageStep(5);
  slider->setMinimumHeight(24);
  slider->setCursor(Qt::PointingHandCursor);
  auto *value = new QLabel;
  value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
  value->setMinimumWidth(value->fontMetrics().horizontalAdvance("100%") + 5);
  theme::setRole(value, "muted");
  auto show = [value](int percent) { value->setText(QStringLiteral("%1%").arg(percent)); };
  QObject::connect(slider, &QSlider::valueChanged, value, show);
  slider->setValue(level);
  show(slider->value());
  row->addWidget(slider, 1);
  row->addWidget(value);
  return slider;
}

#ifdef Q_OS_MACOS
void showMixer(QWidget *parent)
{
  QDialog dialog(parent);
  dialog.setWindowTitle(AudioControls::tr("App mixer"));
  auto *body = new QVBoxLayout(&dialog);
  body->setContentsMargins(20, 18, 20, 18);
  body->setSpacing(12);
  auto *heading = new QLabel(dialog.windowTitle());
  heading->setObjectName("heading");
  body->addWidget(heading);
  auto *hint =
      new QLabel(AudioControls::tr("Play sound in a Mac app to add it here. Levels apply only to shared audio."));
  hint->setWordWrap(true);
  theme::setRole(hint, "muted");
  body->addWidget(hint);
  auto *scroll = new QScrollArea;
  auto *card = new QWidget;
  theme::setRole(card, "card");
  auto *list = new QVBoxLayout(card);
  list->setAlignment(Qt::AlignTop);
  list->setContentsMargins(14, 10, 14, 10);
  list->setSpacing(10);
  scroll->setWidget(card);
  scroll->setWidgetResizable(true);
  body->addWidget(scroll, 1);
  auto *empty = new QLabel(AudioControls::tr("No apps playing audio"));
  empty->setAlignment(Qt::AlignCenter);
  theme::setRole(empty, "muted");
  list->addWidget(empty);
  auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close);
  auto *reset = buttons->addButton(AudioControls::tr("Reset all"), QDialogButtonBox::ResetRole);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  body->addWidget(buttons);
  QMap<QString, QSlider *> sliders;
  bool resetting = false;
  auto levels = Settings::value(Settings::Client::AppVolumes).toMap();
  auto refresh = [&] {
    const auto apps = audio::macAudioApps();
    for (auto it = apps.cbegin(); it != apps.cend(); ++it) {
      const auto id = it.key();
      if (sliders.contains(id) || (!it->playing && !levels.contains(id)))
        continue;
      auto *row = new QHBoxLayout;
      auto *name = new QLabel;
      name->setTextFormat(Qt::PlainText);
      name->setFixedWidth(130);
      name->setText(name->fontMetrics().elidedText(it->name, Qt::ElideRight, name->width()));
      name->setToolTip(it->name);
      row->addWidget(name);
      auto *slider = addLevel(row, it->name, levels.value(id, 100).toInt());
      sliders.insert(id, slider);
      list->addLayout(row);
      QObject::connect(slider, &QSlider::valueChanged, &dialog, [&, id](int value) {
        if (resetting)
          return;
        if (value == 100)
          levels.remove(id);
        else
          levels.insert(id, value);
        Settings::setValue(Settings::Client::AppVolumes, levels);
        reset->setEnabled(!levels.isEmpty());
      });
    }
    empty->setVisible(sliders.isEmpty());
    reset->setEnabled(!levels.isEmpty());
  };
  QObject::connect(reset, &QPushButton::clicked, &dialog, [&] {
    resetting = true;
    for (auto *slider : std::as_const(sliders))
      slider->setValue(100);
    resetting = false;
    levels.clear();
    Settings::setValue(Settings::Client::AppVolumes, levels);
    reset->setEnabled(false);
  });
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, &dialog, refresh);
  refresh();
  timer.start(1000);
  dialog.resize(434, 310);
  dialog.exec();
}
#endif
} // namespace

AudioControls::AudioControls(QWidget *parent) : QWidget(parent)
{
  auto *row = new QHBoxLayout(this);
  // lines up with the text of the row above
  row->setContentsMargins(46, 0, 14, 12);
  row->setSpacing(8);
  m_volume = addLevel(row, tr("Shared audio volume"), 100);
  m_volume->setObjectName("streamVolume");
  m_volume->setToolTip(tr("Adjust shared audio without changing the system volume."));
  m_mixer = new QPushButton(tr("Mixer…"));
  m_mixer->setAccessibleName(tr("App mixer"));
  m_mixer->setToolTip(tr("Set the level of each app"));
  m_mixer->setObjectName("appMixer");
  m_mixer->setFlat(true);
  row->addWidget(m_mixer);
#ifdef Q_OS_MACOS
  connect(m_mixer, &QPushButton::clicked, this, [this] { showMixer(this); });
#endif
  connect(m_volume, &QSlider::valueChanged, this, [this](int percent) {
    if (!m_key.isEmpty() && Settings::isWritable())
      Settings::setValue(m_key, percent);
  });
  hide();
}

void AudioControls::refresh(bool sending, bool playing)
{
  setVisible(sending || playing);
  setEnabled(Settings::isWritable());
  m_mixer->setVisible(sending);
  const auto key = sending ? Settings::Client::AudioVolume : Settings::Server::AudioVolume;
  if (!m_volume->isSliderDown() || key != m_key) {
    m_key.clear();
    m_volume->setValue(Settings::value(key).toInt());
    m_key = key;
  }
}
} // namespace deskflow::gui
