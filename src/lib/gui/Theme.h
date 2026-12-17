/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QColor>
#include <QString>

class QWidget;

//! The one look shared by every window, dialog and menu
namespace deskflow::gui::theme {

//! True when the Appearance setting, or the system when it is "system", asks for dark
[[nodiscard]] bool isDark();

//! \p css with each "@token" replaced by its colour in the current appearance
[[nodiscard]] QString css(QString css);

//! The colour of one token, such as "@accent"
[[nodiscard]] QColor color(const QString &token);

//! Styles the application for the Appearance setting. Call again after the setting changes.
void apply();

//! True when the system asks apps to keep still, so nothing should loop or pulse
[[nodiscard]] bool prefersReducedMotion();

//! Sets the "role" property the style sheet selects on and restyles \p widget
void setRole(QWidget *widget, const QString &role);

} // namespace deskflow::gui::theme
