<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../docs/assets/banner-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="../docs/assets/banner-light.png">
  <img alt="Seamline — One desk across Windows & Mac" src="../docs/assets/banner-dark.png" width="100%">
</picture>

<br/>

[![Download Continuous Build](https://img.shields.io/github/v/release/TOX9C/seamline?include_prereleases&label=Download&color=0a84ff&style=for-the-badge)](https://github.com/TOX9C/seamline/releases)
[![CI](https://img.shields.io/github/actions/workflow/status/TOX9C/seamline/continuous-integration.yml?branch=main&label=CI&style=for-the-badge)](https://github.com/TOX9C/seamline/actions/workflows/continuous-integration.yml)
[![Platforms](https://img.shields.io/badge/Windows%20x64%20%7C%20macOS%20Apple%20Silicon-3a3a3e?style=for-the-badge)](#install)
[![License: GPL-2.0](https://img.shields.io/badge/License-GPL--2.0-2a2a2d?style=for-the-badge)](../LICENSE)

**Share one keyboard, mouse, clipboard, system audio, microphone, and Kanata layout across your Windows PC and Mac.**

[Download](https://github.com/TOX9C/seamline/releases) &middot; [Features](#what-makes-seamline-different) &middot; [Install](#install) &middot; [Guides](#guides) &middot; [Build from Source](../docs/dev/build.md)

</div>

---

**Seamline** is a software KVM built on [Deskflow](https://github.com/deskflow/deskflow), redesigned for real mixed Windows + Mac multi-monitor desks. Instead of treating each computer as one indivisible box and stopping at mouse-and-keyboard sharing, Seamline joins your displays, sound, microphone, and custom keyboard layers over a single authenticated TLS connection.

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="../docs/assets/desk-showcase-dark.png">
    <source media="(prefers-color-scheme: light)" srcset="../docs/assets/desk-showcase-light.png">
    <img alt="Seamline split-display desk architecture" src="../docs/assets/desk-showcase-dark.png" width="100%">
  </picture>
</p>

---

## What Makes Seamline Different

### Split-Display Layouts & Cross-Display Window Dragging
Place individual monitors of one computer on **different sides** of your primary display — for example, `[ MacBook Built-in ] — [ Windows Monitor ] — [ Mac External Monitor ]`.
- Each remote display gets its own edge routing (`MacBook#1`, `MacBook#2`), configured visually from the Display Layout dialog.
- **Drag a Mac window straight past Windows:** grab a title bar (or file/selection), hold it against the inner edge for ~450 ms until the transfer indicator fills, and carry it directly onto the other Mac display without dropping the drag.

### Automatic Game Lock (Windows)
Stop losing your cursor to a side monitor mid-match.
- Automatically locks the cursor to Windows whenever a full-screen or borderless game takes focus.
- Pre-configured **Never lock** exceptions for browsers and video players (`Chrome`, `Edge`, `Firefox`, `Brave`, `Opera`, `VLC`, `mpv`), so full-screen videos still let you cross freely.
- Customize per-app **Always** / **Never** rules in the quick panel, toggle manually with **Scroll Lock**, and check lock status at a glance via a subtle padlock badge on the tray icon.

### Mac System Audio Streaming + Per-App Mixer
Hear your Mac through your main PC's headphones or speakers over the same encrypted TLS link — **no BlackHole, loopback drivers, or extra ports required.**
- Captures macOS 14.2+ system audio natively via Core Audio process taps; local Mac speakers mute while streaming and automatically restore on pause or disconnect.
- Independent **send & receive volume sliders** plus a **live per-app Mac audio mixer** (turn down music while keeping a call at 100%).
- Automatic Windows audio clock-drift correction and burst buffering keep playback smooth without stalling mouse movement.

### Mac Microphone Sharing to Windows
Use your Mac's built-in, USB, or virtual microphone directly in Windows calls and recordings.
- Streams independently of system audio over TLS into Windows via [VB-CABLE](https://vb-audio.com/Cable/).
- Switching microphones or toggling sharing never disconnects your mouse, keyboard, or system audio.

### Embedded Kanata Keyboard Layout Routing
Keep your Mac's custom [Kanata](https://github.com/jtroo/kanata) layers, home-row mods, and tap-hold chords when typing from your Windows keyboard.
- Seamline embeds Kanata 1.11.0 on macOS and forwards raw physical Windows scan codes whenever focus is on a Mac display.
- Moving back to Windows or disconnecting cleanly releases held remote keys and resets pending taps.

### Native-Feeling Shared Mouse & Smooth Clipboard
- **Mac client mouse feel:** smooth scrolling with configurable scroll speed (`0.1×`–`10.0×`) and side-button trackpad gestures (Mission Control, App Exposé, Switch Desktops, Look Up, Zoom, Back/Forward, Show Apps/Desktop).
- **Non-blocking clipboard images:** large Windows screenshots transfer in paced chunks so your cursor stays completely fluid while pasting across machines.
- **Clean Quick Panel:** manage connection, display layout, Game Lock, system audio, and microphone sharing from one compact window with automatic dark/light appearance matching Windows and macOS.

---

## Install

Prebuilt installers are published automatically on the **[Releases](https://github.com/TOX9C/seamline/releases)** page for **Windows x64** and **macOS Apple Silicon (arm64)**.

### Windows (x64)
1. Download and run the latest `seamline-*-windows-x64.msi` from **[Releases](https://github.com/TOX9C/seamline/releases)**.
2. If Windows asks for runtime components, install the [Microsoft Visual C++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist?view=msvc-170#latest-microsoft-visual-c-redistributable-version).
3. *(Optional)* To receive a shared Mac microphone on Windows, install [VB-CABLE](https://vb-audio.com/Cable/) and leave its playback endpoint named **CABLE Input**.

> [!NOTE]
> The MSI installer includes the Windows background service for UAC prompts and lock screens. Portable ZIP archives omit the service.

### macOS (Apple Silicon, macOS 14+)
1. Download `seamline-*-macos-arm64.dmg` from **[Releases](https://github.com/TOX9C/seamline/releases)** and drag **Seamline.app** into `/Applications`.
2. Because continuous builds are self-signed rather than Apple-notarized, clear Gatekeeper quarantine once after copying:
   ```bash
   xattr -dr com.apple.quarantine /Applications/Seamline.app
   ```
3. Launch **Seamline** and grant **Accessibility** (and **Local Network**, when prompted).
   - System audio sharing (macOS 14.2+) prompts for **System Audio Recording** only when enabled.
   - Microphone sharing prompts for **Microphone** access only when enabled.

> [!TIP]
> **Coming from Deskflow?** On first launch, Seamline automatically imports your existing Deskflow configuration and TLS identity into its own profile. Quit Deskflow before starting Seamline since both default to port `24800`. On macOS, permissions do not transfer automatically because Seamline uses its own app identity.

---

## Quick Start

1. **Choose roles in Connection:** Set the computer with your physical keyboard and mouse as the **Main computer (Server)**, and set your other computer as a **Client** pointed at the server's LAN address.
2. **Approve fingerprints:** Keep **Encrypt the connection (TLS)** and **Only accept computers I have approved** enabled — both are required for audio, microphone, and Kanata features.
3. **Arrange displays:** Open **Display layout** to place a Mac's displays on either side of Windows (or open **Advanced…** for arbitrary multi-computer grids).
4. **Enable extras as needed:** Turn on **Play client audio** / **Send system audio**, **Receive microphone** / **Share microphone**, **Game Lock** rules, or Mac **Shared mouse** preferences right from the panel.

---

## In-App Updates

On **Windows x64 (MSI)** and **macOS Apple Silicon**, open **Help → Check for Updates** (or enable automatic update checks in Preferences).

- Seamline checks the [continuous release](https://github.com/TOX9C/seamline/releases/tag/continuous) manifest over HTTPS, verifies the downloaded installer's exact file size and SHA-256 hash, installs it, and reopens automatically.
- Windows may prompt for administrator approval; macOS requires write access to `/Applications/Seamline.app`.

---

## Guides

| Topic | Documentation |
| --- | --- |
| **Split Displays, Cross-PC Window Drag & Game Lock** | [docs/fork/split-displays-and-game-lock.md](../docs/fork/split-displays-and-game-lock.md) |
| **Mac System Audio, Per-App Mixer & Microphone Sharing** | [docs/fork/system-audio.md](../docs/fork/system-audio.md) |
| **Mac Kanata Physical Keyboard Routing** | [docs/fork/kanata.md](../docs/fork/kanata.md) |
| **Configuration File Reference** | [docs/Configuration.md](../docs/Configuration.md) |
| **Building from Source** | [docs/dev/build.md](../docs/dev/build.md) |
| **Reporting Bugs & Security Policy** | [docs/Issues.md](../docs/Issues.md) &middot; [docs/Security.md](../docs/Security.md) |

---

## Upstream & License

Seamline is built on **[Deskflow](https://github.com/deskflow/deskflow)** and preserves its full git history, contributor credits, and licensing.

Licensed under **[GPL-2.0](../LICENSE)** with the **[OpenSSL exception](../LICENSES/LicenseRef-OpenSSL-Exception.txt)**.
