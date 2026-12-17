/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "Theme.h"

#include "common/Constants.h"
#include "common/Settings.h"
#include "gui/StyleUtils.h"
#ifdef Q_OS_MACOS
#include "gui/OSXHelpers.h"
#endif

#include <QApplication>
#include <QEvent>
#include <QLabel>
#include <QMainWindow>
#include <QPalette>
#include <QProxyStyle>
#include <QRegularExpression>
#include <QStyle>
#include <QStyleHints>
#include <QWidget>

#include <algorithm>
#include <array>

#ifdef Q_OS_WIN
#include <windows.h>
// windows.h must come before dwmapi.h
#include <dwmapi.h>
#endif

static void initThemeResources()
{
  Q_INIT_RESOURCE(theme);
}

namespace deskflow::gui::theme {
namespace {

struct Token
{
  const char *name;
  const char *dark;
  const char *light;
};

constexpr std::array kTokens{
    Token{"@window", "#1e1e20", "#f2f2f5"},
    Token{"@card", "#2a2a2d", "#ffffff"},
    Token{"@line", "#38383c", "#e2e2e7"},
    Token{"@ink", "#f2f2f4", "#1d1d1f"},
    Token{"@muted", "#98989f", "#6e6e73"},
    Token{"@accent", "#4ea1ff", "#0068d6"},
    Token{"@hover", "#343437", "#ececf0"},
    Token{"@disabled", "#6e6e73", "#a1a1a6"},
    Token{"@control", "#4a4a4f", "#c7c7cc"},
    Token{"@field", "#48484c", "#c9c9ce"},
    Token{"@primary", "#0a84ff", "#007aff"},
    Token{"@pressed", "#0070e0", "#0062cc"},
    Token{"@danger", "#ff6961", "#d70015"},
    Token{"@warning", "#ffb340", "#b25000"},
    Token{"@tint", "#38383c", "#ededf0"},
    Token{"@button", "#3a3a3e", "#ffffff"},
    Token{"@buttonHover", "#46464a", "#f5f5f7"},
    Token{"@buttonLine", "#3a3a3e", "#d2d2d7"},
    Token{"@mode", "dark", "light"},
};

constexpr auto kStyleSheet = R"(
QMainWindow, QDialog, QDockWidget { background:@window; color:@ink; }
QMainWindow::separator { background:@line; height:1px; }
QLabel, QCheckBox, QRadioButton, QGroupBox { color:@ink; background:transparent; }
QLabel#heading { font-size:17px; font-weight:600; }
QLabel[role="muted"] { color:@muted; }
QLabel[role="warning"] { color:@warning; }
QLabel[role="danger"] { color:@danger; }
QLabel[role="section"] { font-weight:600; }
QLabel:disabled, QCheckBox:disabled, QRadioButton:disabled, QGroupBox:disabled { color:@disabled; }
QWidget[role="card"] { background:@card; border-radius:10px; }

QPushButton { color:@ink; background:@button; border:1px solid @buttonLine; border-radius:7px; padding:5px 13px; font-weight:500; }
QPushButton:hover { background:@buttonHover; }
QPushButton:focus { border-color:@accent; }
QPushButton:pressed, QPushButton:checked { background:@buttonHover; border-color:@accent; }
QPushButton:default { color:white; background:@primary; border-color:@primary; }
QPushButton:default:hover, QPushButton:default:pressed { background:@pressed; }
QPushButton:default:focus { border-color:@accent; }
QPushButton[role="danger"] { color:@danger; }
QPushButton:flat { color:@accent; background:transparent; border-color:transparent; padding:5px 8px; }
QPushButton:flat:hover, QPushButton:flat:checked { background:@hover; }
QPushButton:flat:focus { border-color:@accent; }
QPushButton[role="icon"] { padding:0; }
QPushButton[role="link"] { color:@accent; padding:4px 0; }
QPushButton[role="link"]:hover { background:transparent; text-decoration:underline; }
QPushButton:disabled { color:@disabled; background:@button; border-color:@buttonLine; }
QPushButton:flat:disabled { background:transparent; border-color:transparent; }
QDialogButtonBox { dialogbuttonbox-buttons-have-icons:0; }

QLineEdit, QComboBox, QAbstractSpinBox {
  color:@ink; background:@card; border:1px solid @field; border-radius:7px; padding:5px 9px;
  selection-background-color:@primary; selection-color:white;
}
QLineEdit:focus, QComboBox:focus, QAbstractSpinBox:focus, QPlainTextEdit:focus, QListView:focus { border-color:@accent; }
QLineEdit:disabled, QComboBox:disabled, QAbstractSpinBox:disabled { color:@disabled; border-color:@line; }
QLineEdit[invalid="true"] { border-color:@danger; }
QComboBox { padding-right:28px; min-width:76px; combobox-popup:0; }
QComboBox::drop-down { subcontrol-origin:padding; subcontrol-position:center right; width:26px; border:0; }
QComboBox::down-arrow { image:url(:/theme/down-@mode.svg); width:12px; height:12px; }
QComboBox QLineEdit { border:0; padding:0; background:transparent; }
QComboBox QAbstractItemView {
  color:@ink; background:@card; border:1px solid @line; padding:4px; outline:0;
  selection-background-color:@primary; selection-color:white;
}
QAbstractSpinBox { padding-right:26px; }
QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { subcontrol-origin:border; width:22px; border:0; }
QAbstractSpinBox::up-button { subcontrol-position:top right; margin-top:3px; }
QAbstractSpinBox::down-button { subcontrol-position:bottom right; margin-bottom:3px; }
QAbstractSpinBox::up-arrow { image:url(:/theme/up-@mode.svg); width:9px; height:9px; }
QAbstractSpinBox::down-arrow { image:url(:/theme/down-@mode.svg); width:9px; height:9px; }

QCheckBox, QRadioButton { spacing:8px; padding:2px 0; }
QCheckBox::indicator, QRadioButton::indicator, QGroupBox::indicator, QListView::indicator, QMenu::indicator {
  width:14px; height:14px; border:1px solid @control; background:@card;
}
QCheckBox::indicator, QGroupBox::indicator, QListView::indicator, QMenu::indicator { border-radius:4px; }
QRadioButton::indicator { border-radius:8px; }
QCheckBox::indicator:hover, QRadioButton::indicator:hover, QGroupBox::indicator:hover,
QCheckBox::indicator:focus, QRadioButton::indicator:focus, QGroupBox::indicator:focus { border-color:@accent; }
QCheckBox::indicator:checked, QGroupBox::indicator:checked, QListView::indicator:checked, QMenu::indicator:checked {
  background:@primary; border-color:@primary; image:url(:/theme/check.svg);
}
QCheckBox::indicator:checked:focus, QGroupBox::indicator:checked:focus { border-color:@accent; }
QRadioButton::indicator:checked { width:6px; height:6px; border:5px solid @primary; background:white; }
QRadioButton::indicator:checked:focus { border-color:@primary; }
QCheckBox::indicator:disabled, QRadioButton::indicator:disabled, QGroupBox::indicator:disabled { border-color:@line; background:@window; }
QCheckBox::indicator:checked:disabled, QGroupBox::indicator:checked:disabled { background:@control; border-color:@control; }
QRadioButton::indicator:checked:disabled { border-color:@control; background:@window; }

QDialog#quickDialog QRadioButton { background:@card; border:1px solid @line; border-radius:8px; padding:9px 11px; spacing:10px; }
QDialog#quickDialog QRadioButton:hover, QDialog#quickDialog QRadioButton:focus { border-color:@accent; }
QDialog#quickDialog QRadioButton:checked { background:@hover; border-color:@accent; }
QGroupBox { font-weight:600; border:1px solid @line; border-radius:9px; margin-top:25px; padding:8px 6px; }
QGroupBox:flat { border:0; padding:0; }
QGroupBox::title { subcontrol-origin:margin; subcontrol-position:top left; left:0; padding:2px 0; }
QTabWidget::pane { background:@card; border:0; border-radius:10px; margin-top:6px; }
QTabWidget::tab-bar { left:0; }
QTabBar { background:transparent; }
QTabBar::tab { color:@muted; padding:6px 11px; margin-right:3px; border-radius:7px; border:1px solid transparent; font-weight:500; }
QTabBar::tab:hover { color:@ink; }
QTabBar::tab:selected { color:@ink; background:@button; }
QTabBar::tab:focus { border-color:@accent; }
QTabBar::tab:disabled { color:@disabled; }

QPlainTextEdit, QTextBrowser, QListView, QTableView {
  color:@ink; background:@card; border:1px solid @line; border-radius:8px; padding:4px; outline:0;
  selection-background-color:@primary; selection-color:white;
}
QListView::item { padding:5px 6px; border-radius:5px; }
QListView::item:selected { color:white; background:@primary; }
QSlider::groove:horizontal { height:4px; background:@field; border-radius:2px; }
QSlider::sub-page:horizontal { background:@primary; border-radius:2px; }
QSlider::handle:horizontal { width:16px; margin:-6px 0; background:white; border:1px solid @buttonLine; border-radius:8px; }
QSlider::handle:horizontal:focus { border-color:@accent; }
QScrollArea { background:transparent; border:0; }
QScrollBar { background:transparent; border:0; }
QScrollBar:vertical { width:10px; }
QScrollBar:horizontal { height:10px; }
QScrollBar::handle { background:@control; border-radius:3px; margin:2px; }
QScrollBar::handle:vertical { min-height:28px; }
QScrollBar::handle:horizontal { min-width:28px; }
QScrollBar::add-line, QScrollBar::sub-line { width:0; height:0; }
QScrollBar::add-page, QScrollBar::sub-page { background:transparent; }

QMenuBar { color:@ink; background:@window; border:0; padding:2px 6px; }
QMenuBar::item { background:transparent; padding:5px 9px; border-radius:6px; }
QMenuBar::item:selected { background:@hover; }
QMenu { color:@ink; background:@card; border:1px solid @line; padding:5px; }
QMenu::item { padding:6px 26px 6px 2px; border-radius:5px; }
QMenu::item:selected { background:@hover; }
QMenu::item:disabled { color:@disabled; }
QMenu::separator { height:1px; background:@line; margin:5px 8px; }
QMenu::indicator { margin-left:8px; }
QMessageBox QLabel#qt_msgbox_label { font-size:15px; font-weight:600; min-width:290px; padding:1px 0; }
QMessageBox QLabel#qt_msgbox_informativelabel { color:@muted; min-width:290px; padding:2px 0 10px 0; }
QToolTip { color:@ink; background:@card; border:1px solid @line; padding:4px 6px; }
)";

/// Fusion, without the underlined letters it draws even while Alt is up
class BaseStyle : public QProxyStyle
{
public:
  BaseStyle() : QProxyStyle(QStringLiteral("fusion"))
  {
  }
  int styleHint(
      StyleHint hint, const QStyleOption *option, const QWidget *widget, QStyleHintReturn *data
  ) const override
  {
    return hint == SH_UnderlineShortcut ? 0 : QProxyStyle::styleHint(hint, option, widget, data);
  }
};

//! Keeps the system title bar of every window in the colour of the window below it
class TitleBars final : public QObject
{
public:
  using QObject::QObject;

  static void blend(QWidget *window)
  {
#if defined(Q_OS_MACOS)
    // a heading already names the dialog, so a second name above it is noise
    const bool named = !qobject_cast<QMainWindow *>(window) && window->findChild<QLabel *>("heading");
    blendTitleBar(window, color("@window"), named);
#elif defined(Q_OS_WIN)
    // Windows 11 only; older versions refuse the attributes and keep the bar Qt gave them
    constexpr DWORD kCaptionColor = 35;
    constexpr DWORD kTextColor = 36;
    const auto set = [window](DWORD attribute, const QColor &value) {
      const COLORREF rgb = RGB(value.red(), value.green(), value.blue());
      DwmSetWindowAttribute(reinterpret_cast<HWND>(window->winId()), attribute, &rgb, sizeof(rgb));
    };
    set(kCaptionColor, color("@window"));
    set(kTextColor, color("@ink"));
#else
    Q_UNUSED(window)
#endif
  }

  bool eventFilter(QObject *watched, QEvent *event) override
  {
    if (event->type() == QEvent::Show || event->type() == QEvent::WindowTitleChange) {
      if (auto *window = qobject_cast<QWidget *>(watched); window && isFramed(window) && window->isVisible())
        blend(window);
    }
    return false;
  }

  static bool isFramed(const QWidget *widget)
  {
    return widget->isWindow() && (widget->windowType() == Qt::Window || widget->windowType() == Qt::Dialog);
  }
};

//! What the platform asked for, read before this theme replaces its palette
bool isPlatformDark()
{
  static const bool dark = isDarkMode();
  return dark;
}

QPalette palette()
{
  QPalette result;
  const auto set = [&result](QPalette::ColorRole role, const QString &token) { result.setColor(role, color(token)); };
  set(QPalette::Window, "@window");
  set(QPalette::Base, "@card");
  set(QPalette::AlternateBase, "@window");
  set(QPalette::Button, "@card");
  set(QPalette::ToolTipBase, "@card");
  for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::ToolTipText})
    set(role, "@ink");
  set(QPalette::PlaceholderText, "@muted");
  set(QPalette::Link, "@accent");
  set(QPalette::LinkVisited, "@accent");
  set(QPalette::Highlight, "@primary");
  result.setColor(QPalette::HighlightedText, Qt::white);
  for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
    result.setColor(QPalette::Disabled, role, color("@disabled"));
  return result;
}

void paint()
{
  static QString painted;
  const auto sheet = css(QString::fromLatin1(kStyleSheet));
  if (sheet == painted && qApp->styleSheet() == sheet)
    return;
  painted = sheet;
  qApp->setPalette(palette());
  qApp->setStyleSheet(sheet);
  for (auto *widget : QApplication::topLevelWidgets()) {
    if (TitleBars::isFramed(widget) && widget->isVisible())
      TitleBars::blend(widget);
  }
}

void setUpOnce()
{
  static bool done = false;
  if (done)
    return;
  done = true;
  static_cast<void>(isPlatformDark());
  initThemeResources();
  // One base style everywhere, so a control looks and measures the same on each computer
  QApplication::setStyle(new BaseStyle);
  auto font = QApplication::font();
  font.setPixelSize(13);
  QApplication::setFont(font);
  // Only some entries ever had an icon, which left the rest of each menu ragged
  QCoreApplication::setAttribute(Qt::AA_DontShowIconsInMenus);
  qApp->installEventFilter(new TitleBars(qApp));
  QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, qApp, [] { paint(); });
}

} // namespace

bool isDark()
{
  const auto choice = Settings::value(Settings::Gui::Appearance).toString();
  if (choice == "light" || choice == "dark")
    return choice == "dark";
  const auto scheme = QGuiApplication::styleHints()->colorScheme();
  return scheme == Qt::ColorScheme::Unknown ? isPlatformDark() : scheme == Qt::ColorScheme::Dark;
}

QString css(QString css)
{
  // whole names only, so "@button" never eats the start of "@buttonLine"
  static const QRegularExpression kName(QStringLiteral("@[A-Za-z]+"));
  const bool dark = isDark();
  QString result;
  qsizetype done = 0;
  for (const auto &match : kName.globalMatch(css)) {
    const auto name = match.capturedView();
    const auto token = std::ranges::find_if(kTokens, [&name](const Token &t) { return name == QLatin1String(t.name); });
    result += QStringView(css).sliced(done, match.capturedStart() - done);
    if (token == kTokens.end())
      result += name;
    else
      result += QLatin1String(dark ? token->dark : token->light);
    done = match.capturedEnd();
  }
  return result + QStringView(css).sliced(done);
}

QColor color(const QString &token)
{
  return QColor(css(token));
}

void apply()
{
  setUpOnce();
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
  const auto choice = Settings::value(Settings::Gui::Appearance).toString();
  QGuiApplication::styleHints()->setColorScheme(
      choice == "dark"    ? Qt::ColorScheme::Dark
      : choice == "light" ? Qt::ColorScheme::Light
                          : Qt::ColorScheme::Unknown
  );
#endif
  paint();
}

bool prefersReducedMotion()
{
#if defined(Q_OS_MACOS)
  return isOSXReduceMotion();
#elif defined(Q_OS_WIN)
  BOOL animate = TRUE;
  return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0) && !animate;
#else
  return false;
#endif
}

void setRole(QWidget *widget, const QString &role)
{
  if (widget->property("role").toString() == role)
    return;
  widget->setProperty("role", role);
  widget->style()->unpolish(widget);
  widget->style()->polish(widget);
  // labels cache their size and only measure again on this event
  QEvent restyled(QEvent::StyleChange);
  QCoreApplication::sendEvent(widget, &restyled);
  widget->updateGeometry();
}

} // namespace deskflow::gui::theme
