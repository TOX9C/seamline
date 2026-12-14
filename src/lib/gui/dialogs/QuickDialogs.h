/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

class QWidget;
class ServerConfig;

namespace deskflow::gui {
enum class LayoutResult
{
  Unchanged,
  Changed,
  Advanced
};
LayoutResult chooseDisplayLayout(QWidget *parent, ServerConfig &config);
enum class PreferencesResult
{
  Close,
  RestartClient,
  Advanced
};
PreferencesResult showPreferences(QWidget *parent);
bool editGameRules(QWidget *parent);
} // namespace deskflow::gui
