/*
 * SPDX-FileCopyrightText: (C) 2026 Seamline contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */
#pragma once

#include "base/Event.h"

#include <cstdint>
#include <iterator>

namespace deskflow::keyboard {

// Keep scan codes out of the character mapper, half-duplex lock logic and broadcasts.
struct PhysicalKey final : EventData
{
  PhysicalKey(uint16_t button, bool pressed) : scan(button), down(pressed)
  {
  }
  uint16_t scan;
  bool down;
};

// Windows set 1 scan code (bit 8 = E0) to USB keyboard page 0x07.
// Unknown buttons including consumer/media keys retain normal Seamline handling.
constexpr uint8_t hidUsage(uint16_t scan)
{
  constexpr uint8_t base[] = {
      // 00-0f: Escape, digits, punctuation, Backspace, Tab
      0, 41, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 45, 46, 42, 43,
      // 10-1f: Q..P, brackets, Enter, left Control, A, S
      20, 26, 8, 21, 23, 28, 24, 12, 18, 19, 47, 48, 40, 224, 4, 22,
      // 20-2f: D..L, punctuation, left Shift, backslash, Z..V
      7, 9, 10, 11, 13, 14, 15, 51, 52, 53, 225, 49, 29, 27, 6, 25,
      // 30-3f: B..M, punctuation, right Shift, keypad *, left Alt, Space, Caps, F1..F5
      5, 17, 16, 54, 55, 56, 229, 85, 226, 44, 57, 58, 59, 60, 61, 62,
      // 40-4f: F6..F10, Pause (ambiguous), Scroll Lock (server hotkey), keypad
      63, 64, 65, 66, 67, 0, 0, 95, 96, 97, 86, 92, 93, 94, 87, 89,
      // 50-58: keypad, ISO key, F11..F12
      90, 91, 98, 99, 0, 0, 100, 68, 69
  };
  if (scan < std::size(base))
    return base[scan];
  if (scan >= 0x64 && scan <= 0x6b)
    return static_cast<uint8_t>(104 + scan - 0x64); // F13..F20
  switch (scan) {
  case 0x11c:
    return 88; // keypad Enter
  case 0x11d:
    return 228; // right Ctrl
  case 0x135:
    return 84; // keypad /
  case 0x138:
    return 230; // right Alt
  case 0x145:
    return 83; // Num Lock
  case 0x147:
    return 74; // Home
  case 0x148:
    return 82; // Up
  case 0x149:
    return 75; // Page Up
  case 0x14b:
    return 80; // Left
  case 0x14d:
    return 79; // Right
  case 0x14f:
    return 77; // End
  case 0x150:
    return 81; // Down
  case 0x151:
    return 78; // Page Down
  case 0x152:
    return 73; // Insert
  case 0x153:
    return 76; // Delete
  case 0x15b:
    return 227; // left Windows
  case 0x15c:
    return 231; // right Windows
  default:
    return 0;
  }
}

class PhysicalKeyboard
{
public:
  virtual ~PhysicalKeyboard() = default;
  virtual bool key(uint8_t usage, bool down) = 0;
  virtual void reset() = 0;
};

} // namespace deskflow::keyboard
