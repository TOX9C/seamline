/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2021 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "LineEditValidator.h"
#include "ValidationError.h"

#include <QLineEdit>
#include <QStyle>
#include <QValidator>

namespace validators {

LineEditValidator::LineEditValidator(QLineEdit *lineEdit, ValidationError *error)
    : m_pError(error),
      m_pLineEdit(lineEdit)
{

  if (!m_pLineEdit) {
    qCritical("validator line edit not set");
  }
}

void LineEditValidator::addValidator(std::unique_ptr<IStringValidator> validator)
{
  m_Validators.push_back(std::move(validator));
}

QValidator::State LineEditValidator::validate(QString &input, int &) const
{
  if (!m_pLineEdit) {
    qCritical("cannot validate input, no line edit set");
    return Intermediate;
  }

  QString errorMessage;
  for (const auto &validator : m_Validators) {
    if (!validator->validate(input)) {
      errorMessage = validator->getMessage();
      break;
    }
  }

  const bool isEmpty = errorMessage.isEmpty();

  if (m_pLineEdit->property("invalid").toBool() == isEmpty) {
    m_pLineEdit->setProperty("invalid", !isEmpty);
    m_pLineEdit->style()->unpolish(m_pLineEdit);
    m_pLineEdit->style()->polish(m_pLineEdit);
  }

  if (m_pError) {
    m_pError->setMessage(errorMessage);
  }

  return isEmpty ? Acceptable : Intermediate;
}

} // namespace validators
