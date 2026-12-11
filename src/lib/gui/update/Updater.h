/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "Update.h"

#include <QCryptographicHash>
#include <QFile>
#include <QNetworkAccessManager>
#include <QTemporaryDir>

#include <memory>

namespace deskflow::gui::update {

class Updater : public QObject
{
  Q_OBJECT

public:
  explicit Updater(QObject *parent = nullptr);
  static bool supported();
  const Machine &state() const
  {
    return m_state;
  }
  void check(bool manual);
  void download();

Q_SIGNALS:
  void changed();
  void quitToInstall();

private:
  QNetworkReply *get(const QUrl &url, int timeout);
  void fail(const QString &reason);
  void install();

  Machine m_state;
  QNetworkAccessManager m_network;
  std::unique_ptr<QTemporaryDir> m_directory;
  QFile m_file;
  QCryptographicHash m_hash{QCryptographicHash::Sha256};
};

} // namespace deskflow::gui::update
