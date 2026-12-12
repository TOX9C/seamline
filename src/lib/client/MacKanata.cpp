/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "client/MacKanata.h"

#include "base/IEventQueue.h"
#include "base/Log.h"
#include "common/Settings.h"
#include "net/NetworkAddress.h"
#include "platform/OSXComputer.h"

#include <QFileInfo>
#include <QSettings>

#include <algorithm>
#include <chrono>
#include <optional>
#include <vector>

namespace deskflow::keyboard {
namespace {

struct Engine;
extern "C"
{
  Engine *seamline_kanata_open(const char *);
  int seamline_kanata_step(Engine *, uint8_t, bool, uint16_t, void *, void (*)(void *, uint8_t, bool));
  void seamline_kanata_close(Engine *);
}

// Convert the output of the layout engine directly to physical Mac positions.
// In particular, never ask the character mapper to find a shifted '3'.
std::optional<uint16_t> macKey(uint8_t usage)
{
  constexpr uint16_t typing[] = {
      kVK_ANSI_A,
      kVK_ANSI_B,
      kVK_ANSI_C,
      kVK_ANSI_D,
      kVK_ANSI_E,
      kVK_ANSI_F,
      kVK_ANSI_G,
      kVK_ANSI_H,
      kVK_ANSI_I,
      kVK_ANSI_J,
      kVK_ANSI_K,
      kVK_ANSI_L,
      kVK_ANSI_M,
      kVK_ANSI_N,
      kVK_ANSI_O,
      kVK_ANSI_P,
      kVK_ANSI_Q,
      kVK_ANSI_R,
      kVK_ANSI_S,
      kVK_ANSI_T,
      kVK_ANSI_U,
      kVK_ANSI_V,
      kVK_ANSI_W,
      kVK_ANSI_X,
      kVK_ANSI_Y,
      kVK_ANSI_Z,
      kVK_ANSI_1,
      kVK_ANSI_2,
      kVK_ANSI_3,
      kVK_ANSI_4,
      kVK_ANSI_5,
      kVK_ANSI_6,
      kVK_ANSI_7,
      kVK_ANSI_8,
      kVK_ANSI_9,
      kVK_ANSI_0,
      kVK_Return,
      kVK_Escape,
      kVK_Delete,
      kVK_Tab,
      kVK_Space,
      kVK_ANSI_Minus,
      kVK_ANSI_Equal,
      kVK_ANSI_LeftBracket,
      kVK_ANSI_RightBracket,
      kVK_ANSI_Backslash,
      kVK_ANSI_Backslash,
      kVK_ANSI_Semicolon,
      kVK_ANSI_Quote,
      kVK_ANSI_Grave,
      kVK_ANSI_Comma,
      kVK_ANSI_Period,
      kVK_ANSI_Slash,
      kVK_CapsLock,
      kVK_F1,
      kVK_F2,
      kVK_F3,
      kVK_F4,
      kVK_F5,
      kVK_F6,
      kVK_F7,
      kVK_F8,
      kVK_F9,
      kVK_F10,
      kVK_F11,
      kVK_F12
  };
  constexpr uint16_t navigation[] = {
      kVK_Help,
      kVK_Home,
      kVK_PageUp,
      kVK_ForwardDelete,
      kVK_End,
      kVK_PageDown,
      kVK_RightArrow,
      kVK_LeftArrow,
      kVK_DownArrow,
      kVK_UpArrow,
      kVK_ANSI_KeypadClear,
      kVK_ANSI_KeypadDivide,
      kVK_ANSI_KeypadMultiply,
      kVK_ANSI_KeypadMinus,
      kVK_ANSI_KeypadPlus,
      kVK_ANSI_KeypadEnter,
      kVK_ANSI_Keypad1,
      kVK_ANSI_Keypad2,
      kVK_ANSI_Keypad3,
      kVK_ANSI_Keypad4,
      kVK_ANSI_Keypad5,
      kVK_ANSI_Keypad6,
      kVK_ANSI_Keypad7,
      kVK_ANSI_Keypad8,
      kVK_ANSI_Keypad9,
      kVK_ANSI_Keypad0,
      kVK_ANSI_KeypadDecimal,
      kVK_ISO_Section
  };
  constexpr uint16_t extra[] = {
      kVK_ANSI_KeypadEquals, kVK_F13, kVK_F14, kVK_F15, kVK_F16, kVK_F17, kVK_F18, kVK_F19, kVK_F20
  };
  constexpr uint16_t modifiers[] = {kVK_Control,      kVK_Shift,      kVK_Option,      kVK_Command,
                                    kVK_RightControl, kVK_RightShift, kVK_RightOption, kVK_RightCommand};
  if (usage >= 4 && usage < 4 + std::size(typing))
    return typing[usage - 4];
  if (usage >= 73 && usage < 73 + std::size(navigation))
    return navigation[usage - 73];
  if (usage >= 103 && usage < 103 + std::size(extra))
    return extra[usage - 103];
  if (usage >= 224 && usage < 224 + std::size(modifiers))
    return modifiers[usage - 224];
  return std::nullopt;
}

class MacKanata final : public PhysicalKeyboard
{
public:
  MacKanata(IEventQueue *events, const QString &path, PostKey post)
      : m_events(events),
        m_path(path.toUtf8()),
        m_post(std::move(post))
  {
  }

  ~MacKanata() override
  {
    reset();
  }

  bool start()
  {
    m_engine = seamline_kanata_open(m_path.constData());
    return m_engine != nullptr;
  }

  bool key(uint8_t usage, bool down) override
  {
    if (!macKey(usage) || (!m_engine && !start()))
      return false;
    return advance(usage, down);
  }

  void reset() override
  {
    stopTimer();
    // Drop unresolved tap-holds without turning them into taps on focus loss.
    seamline_kanata_close(m_engine);
    m_engine = nullptr;
    for (auto it = m_held.rbegin(); it != m_held.rend(); ++it)
      m_post(*it, false);
    m_held.clear();
  }

private:
  using Clock = std::chrono::steady_clock;

  void stopTimer()
  {
    if (m_timer) {
      m_events->removeHandler(EventTypes::Timer, m_timer);
      m_events->deleteTimer(m_timer);
      m_timer = nullptr;
    }
  }

  static void output(void *context, uint8_t usage, bool down)
  {
    auto &self = *static_cast<MacKanata *>(context);
    if (const auto key = macKey(usage)) {
      auto &held = self.m_held;
      if (down) {
        if (std::find(held.begin(), held.end(), *key) == held.end())
          held.push_back(*key);
      } else {
        std::erase(held, *key);
      }
      self.m_post(*key, down);
    }
  }

  bool advance(uint8_t usage, bool down)
  {
    using namespace std::chrono;
    const auto now = Clock::now();
    const auto elapsed = m_timer ? duration_cast<milliseconds>(now - m_last) : milliseconds(0);
    m_last = m_timer ? m_last + elapsed : now;
    const auto ticks = static_cast<uint16_t>(std::min(elapsed, milliseconds(1000)).count());
    const int idle = seamline_kanata_step(m_engine, usage, down, ticks, this, output);
    if (idle < 0) {
      LOG_ERR("Kanata processing failed, releasing remote keyboard");
      reset();
      return false;
    }
    if (idle) {
      stopTimer();
    } else if (!m_timer) {
      m_timer = m_events->newTimer(0.001, nullptr);
      m_events->addHandler(EventTypes::Timer, m_timer, [this](const auto &) { advance(0, false); });
    }
    return true;
  }

  IEventQueue *m_events;
  QByteArray m_path;
  PostKey m_post;
  Engine *m_engine = nullptr;
  EventQueueTimer *m_timer = nullptr;
  Clock::time_point m_last;
  std::vector<uint16_t> m_held;
};

} // namespace

std::unique_ptr<PhysicalKeyboard> loadKanata(IEventQueue *events, const QString &path, PostKey post)
{
  auto keyboard = std::make_unique<MacKanata>(events, path, std::move(post));
  if (!QFileInfo(path).isAbsolute() || !keyboard->start()) {
    LOG_WARN("Kanata configuration unavailable or invalid, using standard keyboard translation");
    return {};
  }
  return keyboard;
}

std::unique_ptr<PhysicalKeyboard>
openKanata(IEventQueue *events, IPlatformComputer *computer, const NetworkAddress &peer)
{
  // Local opt-in only. Never take a config path or a command from the remote computer.
  QSettings profile(Settings::settingsPath() + "/kanata.ini", QSettings::IniFormat);
  auto *mac = dynamic_cast<OSXComputer *>(computer);
  if (!mac || profile.value("server").toString() != QString::fromStdString(peer.getHostname()) ||
      profile.value("port", 24800).toInt() != peer.getPort())
    return {};
  auto keyboard = loadKanata(events, profile.value("config").toString(), [mac](uint16_t key, bool down) {
    mac->postVirtualKey(key, down);
  });
  if (keyboard)
    LOG_INFO("requesting physical keyboard input for Kanata");
  return keyboard;
}

} // namespace deskflow::keyboard
