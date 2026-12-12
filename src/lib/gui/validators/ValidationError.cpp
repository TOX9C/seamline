/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2024 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ValidationError.h"

#include "gui/Theme.h"

#include <QLabel>

namespace validators {

ValidationError::ValidationError(QObject *parent, QLabel *label) : QObject(parent), m_label(label)
{
  if (!m_label)
    return;

  m_label->clear();
  m_label->hide();
  deskflow::gui::theme::setRole(m_label, QStringLiteral("danger"));
}

const QString &ValidationError::message() const
{
  return m_message;
}

void ValidationError::setMessage(const QString &message)
{
  if (m_message == message)
    return;

  m_message = message;

  if (!m_label)
    return;

  m_label->setText(message);
  m_label->setVisible(!message.isEmpty());
}

} // namespace validators
