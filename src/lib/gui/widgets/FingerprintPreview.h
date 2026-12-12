/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include "net/Fingerprint.h"

#include <QWidget>

//! One fingerprint as a picture, which is quick to compare, and as a number, which is exact
class FingerprintPreview : public QWidget
{
  Q_OBJECT
public:
  explicit FingerprintPreview(QWidget *parent, const Fingerprint &fingerprint = {}, const QString &title = {});
  ~FingerprintPreview() override = default;
};
