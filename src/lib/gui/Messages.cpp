/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2024 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "Messages.h"

#include "Logger.h"

#include "common/Settings.h"
#include "common/UrlConstants.h"
#include "common/VersionInfo.h"

#include <QCheckBox>
#include <QMessageBox>
#include <QPushButton>
#include <memory>

namespace deskflow::gui::messages {

struct Errors
{
  static std::unique_ptr<QMessageBox> s_criticalMessage;
  static QStringList s_ignoredErrors;
};

std::unique_ptr<QMessageBox> Errors::s_criticalMessage;
QStringList Errors::s_ignoredErrors;

void raiseCriticalDialog()
{
  if (Errors::s_criticalMessage) {
    Errors::s_criticalMessage->raise();
  }
}

namespace {

//! \p text says what happened in a few words, \p details the rest
void compose(QMessageBox &box, QMessageBox::Icon icon, const QString &text, const QString &details)
{
  box.setIcon(icon);
  box.setWindowTitle(kAppName);
  box.setText(text);
  box.setInformativeText(details);
}

void showMessage(QWidget *parent, QMessageBox::Icon icon, const QString &text, const QString &details)
{
  QMessageBox box(parent);
  compose(box, icon, text, details);
  box.exec();
}

} // namespace

void showWarning(QWidget *parent, const QString &text, const QString &details)
{
  showMessage(parent, QMessageBox::Warning, text, details);
}

void showErrorDialog(const QString &message, const QString &fileLine, QtMsgType type)
{
  const bool fatal = type == QtFatalMsg;
  const auto text = fatal ? QObject::tr("%1 has to close").arg(kAppName) : QObject::tr("Something went wrong");
  // the two parts of the error are not ours, so nothing in them may act as markup
  const auto details =
      QObject::tr(R"(<p>Please <a href="%1">report this</a> and include the error below.</p>)").arg(kUrlHelp) +
      QStringLiteral("<pre>v%1\n%2\n%3</pre>")
          .arg(QLatin1String(kVersion), message.toHtmlEscaped(), fileLine.toHtmlEscaped());

  if (fatal) {
    // create a blocking message box for fatal errors, as we want to wait
    // until the dialog is dismissed before aborting the app.
    QMessageBox box;
    compose(box, QMessageBox::Critical, text, details);
    box.setStandardButtons(QMessageBox::Close);
    box.exec();
    return;
  }

  if (!Errors::s_ignoredErrors.contains(message)) {
    // prevent message boxes piling up by deleting the last one if it exists.
    // if none exists yet, then nothing will happen.
    Errors::s_criticalMessage.reset();

    // as we don't abort for critical messages, create a new non-blocking
    // message box. this is so that we don't block the message handler; if we
    // did, we would prevent new messages from being logged properly.
    // the memory will stay allocated until the app exits, which is acceptable.
    Errors::s_criticalMessage = std::make_unique<QMessageBox>();
    compose(*Errors::s_criticalMessage, QMessageBox::Critical, text, details);
    Errors::s_criticalMessage->setStandardButtons(QMessageBox::Ok | QMessageBox::Ignore);

    QObject::connect(
        Errors::s_criticalMessage.get(), &QMessageBox::finished, //
        [message](int result) {
          if (result == QMessageBox::Ignore) {
            Errors::s_ignoredErrors.append(message);
          }
        }
    );
    Errors::s_criticalMessage->open();
  }
}

QString fileLine(const QMessageLogContext &context)
{
  if (!context.file) {
    return {};
  }
  return QStringLiteral("%1:%2").arg(context.file, QString::number(context.line));
}

void messageHandler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
  const auto fileLine = messages::fileLine(context);
  Logger::instance()->handleMessage(type, fileLine, message);

  if (type == QtFatalMsg || type == QtCriticalMsg) {
    showErrorDialog(message, fileLine, type);
  }

  if (type == QtFatalMsg) {
    // developers: if you hit this line in your debugger, traverse the stack
    // to find the cause of the fatal error. important: crash the app on fatal
    // error to prevent the app being used in a broken state.
    //
    // hint: if you don't want to crash, but still want to show an error
    // message, use `qCritical()` instead of `qFatal()`. you should use
    // fatal errors when the app is in an unrecoverable state; i.e. it cannot
    // function correctly in it's current state and must be restarted.
    abort();
  }
}

void showCloseReminder(QWidget *parent)
{
#if defined(Q_OS_MACOS)
  auto details = QObject::tr("Open it again from the menu bar. You can change this in Preferences.");
#else
  auto details = QObject::tr("Open it again from the icon near the clock. You can change this in Preferences.");
#endif

#if defined(Q_OS_LINUX)
  details.append(
      QObject::tr(
          "<p>On GNOME the icon may be hidden. "
          R"(<a href="%1">Enable an extension</a> to see it.</p>)"
      )
          .arg(kUrlGnomeTrayFix)
  );
#endif

  showMessage(parent, QMessageBox::Information, QObject::tr("%1 is still running").arg(kAppName), details);
}

void showFirstServerStartMessage(QWidget *parent)
{
  showMessage(
      parent, QMessageBox::Information, QObject::tr("Ready to share"),
      QObject::tr("Open %1 on your other computer and choose Receive. This computer asks you before it adds a new one.")
          .arg(kAppName)
  );
}

void showFirstConnectedMessage(QWidget *parent)
{
  const bool server =
      Settings::value(Settings::Core::CoreMode).value<Settings::CoreMode>() == Settings::CoreMode::Server;
  auto details = server ? QObject::tr("Move the mouse past the edge of the screen to reach the other computer.")
                        : QObject::tr("The other computer can now control this one.");

  const bool stopsWithWindow =
      Settings::value(Settings::Core::ProcessMode).value<Settings::ProcessMode>() == Settings::ProcessMode::Desktop &&
      !Settings::value(Settings::Gui::CloseToTray).toBool();
  details.append(QStringLiteral("\n\n"));
  details.append(
      stopsWithWindow ? QObject::tr("Keep this window open or minimized. Closing it ends the connection.")
                      : QObject::tr("You can close this window. The connection stays on in the background.")
  );
  showMessage(parent, QMessageBox::Information, QObject::tr("Your computers are connected"), details);
}

bool showNewClientPrompt(QWidget *parent, const QString &clientName)
{
  if (Settings::value(Settings::Security::TlsEnabled).toBool() &&
      Settings::value(Settings::Security::CheckPeers).toBool()) {
    // When peer auth is enabled you will be prompted to allow the connection before seeing this dialog.
    // This is why we do not show a dialog with an option to ignore the new client
    showMessage(
        parent, QMessageBox::Information, QObject::tr("%1 can connect now").arg(clientName),
        QObject::tr("Next, place it in the display layout so the cursor can reach it.")
    );
    return true;
  }
  QMessageBox message(parent);
  compose(
      message, QMessageBox::Question, QObject::tr("%1 wants to connect").arg(clientName),
      QObject::tr("Add it to let this keyboard and mouse control it.")
  );
  message.addButton(QObject::tr("Ignore"), QMessageBox::RejectRole);
  const auto add = message.addButton(QObject::tr("Add computer"), QMessageBox::AcceptRole);
  message.setDefaultButton(add);
  message.exec();
  return message.buttonRole(message.clickedButton()) == QMessageBox::AcceptRole;
}

bool showDaemonOffline(QWidget *parent)
{
  QMessageBox message(parent);
  compose(
      message, QMessageBox::Warning, QObject::tr("The background service is not running"),
      QObject::tr(
          "%1 needs it to work on the login screen and in administrator prompts.\n\n"
          "Try again, or restart the %1 service in Windows Services. If you stopped it on purpose, turn it off here."
      )
          .arg(kAppName)
  );

  const auto retry = message.addButton(QObject::tr("Try again"), QMessageBox::AcceptRole);
  const auto ignore = message.addButton(QObject::tr("Not now"), QMessageBox::RejectRole);
  const auto disable = message.addButton(QObject::tr("Turn off service"), QMessageBox::ActionRole);
  message.setDefaultButton(retry);
  message.setEscapeButton(ignore);
  message.exec();

  if (message.clickedButton() == disable) {
    Settings::setValue(Settings::Core::ProcessMode, Settings::ProcessMode::Desktop);
    return false;
  }
  return message.clickedButton() != ignore;
}

} // namespace deskflow::gui::messages
