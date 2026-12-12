# Split displays and game lock

This document explains two changes in this fork of Deskflow and why they are shaped the way they are.

The target desk has three screens in a row:

```
[ MacBook built-in ]  [ Windows monitor ]  [ Mac external monitor ]
      Mac display        Windows (server)        Mac display
```

The Windows PC is the server. The keyboard and mouse are on the Windows PC. The Mac is a client.

## Problem 1: the Mac is one rectangle

Deskflow treats every computer as one rectangle. On the client, `OSXComputer` joins all active displays into one bounding box and reports it to the server in the `DINF` message. The server tracks the client cursor from mouse deltas in `Server::onMouseMoveSecondary` and checks the edges of that one box.

As a result, the Mac can sit on one side of Windows only. To reach the external monitor, you leave Windows to the left, cross the built-in display, and continue right.

### Behavior after the change

- Moving off the right edge of Windows enters the left edge of the external monitor.
- Moving off the left edge of Windows enters the right edge of the built-in display.
- The right edge of the built-in display and the left edge of the external monitor both lead back to Windows.
- A left-button drag can cross directly between the two Mac displays.

### Dragging a window past Windows

Grab a Mac window by its title bar. Drag the pointer to the right edge of the built-in display and hold it there for about half a second. A small arrow and progress bar appear beside the pointer with the other display’s name. Keep holding the button as the window moves across, then position it and release. The left edge of the external display works in reverse. Pull away from the edge or release early to cancel the transfer.

The server looks for two display tiles of the same client separated by the primary computer. Both displays must be connected. The trigger uses the last 16 points of the inner edge and a 450 ms hold. Cursor lock and locked corners take precedence. The server sees button presses and motion, so this also applies to other left-button drags, including files and text selections.

The server sends a temporary `DDRG` option for the Mac hint and a normal mouse move for the transfer. The client stays active throughout, preserving the original button press. Older split-display clients ignore the hint option. Update the Windows server for routing and the Mac client for the popup.

### Data shape

Each layout tile can target one display of a computer instead of the whole computer.

```cpp
// One display of a client, in that client's own coordinates.
struct DisplayRect {
  int32_t x, y, w, h;
};

// Parsed once from a layout name such as "MacBook-Air#2".
struct DisplayTarget {
  std::string computer;            // "MacBook-Air"
  std::optional<uint8_t> display;  // 2, or none for the whole computer
};
```

Display numbers start at 1 and follow the macOS arrangement from left to right, then from top to bottom. Display 1 is the leftmost display in **System Settings > Displays > Arrange**. A mirrored pair reports one rectangle twice and counts as one display.

The server keeps one more piece of state next to `m_active`. That state is the active display index, which is empty when the whole computer is active. Every edge check on a secondary computer uses the rectangle of the active display when one is set, and the whole shape when none is set. One function, `Server::cursorBounds`, makes that choice.

The neighbor walk that used to live in `Server` is now `DisplayRouter` in `src/lib/server/DisplayRouting.h`. It works on layout cell names and rectangles only, so unit tests drive it without a running server.

A switch that crosses no edge, such as a hotkey or the end of the screen saver, must land on a cell that exists in the layout. Otherwise the cursor has no edge to leave by. `DisplayRouter::displayAt` picks the cell in this order:

1. The display under the cursor, when the layout has a cell for it.
2. The whole computer, when the layout links the computer's own name or has no display cell for it.
3. The display with a cell that is nearest the cursor. The cursor moves onto that display.
4. The first display cell, when the client reported none of the displays that have a cell. Its bounds are the whole computer.

Display numbers follow the arrangement, so plugging or unplugging a display can renumber them. When the shape or display list of the active client changes, or a reloaded config changes the layout, the server finds the active cell again from the cursor the same way.

### Config file

The links section creates a cell such as `MacBook-Air#2` the first time it names it. The base computer, `MacBook-Air`, must be a known computer, and the display cell starts with its options. The client still connects as `MacBook-Air`.

Before this change, `#` started a comment anywhere in a line, so `MacBook-Air#2` read as `MacBook-Air`. Now `#` starts a comment only at the start of a line or after a space or tab. A line such as `right = MacBook-Air#2 # external` keeps both the name and the comment. A config that put a comment directly after a word, such as `right = Mac#note`, now reads the whole word as a name.

### Protocol

1. The client sends a new message, `DDSP`, after `DINF`. `DDSP` carries the list of display rectangles. Its format is `DDSP%4I`: x, y, width and height of each display, as signed 32-bit values.
2. The client also sends `DDSP` when macOS reports a display change through `CGDisplayRegisterReconfigurationCallback`.
3. A new `ClientProxy1_9` handles `DDSP`. This follows the existing pattern of one proxy class per protocol minor version. When a list differs from the last one, it raises `ComputerShapeChanged`, as `DINF` does, because `DDSP` can arrive after the server has handled `DINF`.
4. The protocol minor version goes from 8 to 9. An upstream Deskflow server or client at 1.8 does not get the message.

A client that never sends `DDSP` behaves as it does today when the layout uses its plain name. When the layout uses only display cells, a switch that crosses no edge enters the first display cell. A layout name with `#n` that points at a missing display falls back to the whole computer and logs a warning each time the cursor enters it. The cell keeps its links, so the cursor can still return.

### Layout editor

The server GUI writes `section: links` from grid adjacency in `ServerConfig.cpp`. Each tile gets a **Display** setting in `ComputerSettingsDialog` with the choices **Whole computer** and **Display 1** to **Display 8**. The tile writes its name to the config file as `name#n`. Two tiles can use the same computer name if their display numbers differ. The server tile has no Display setting.

The settings of a computer, such as modifier keys and dead corners, are stored by computer name, so all tiles of one computer share them. The dialog shows them as soon as a tile is named after a computer in the layout, and saving one tile updates the others. When the name stops matching, the dialog shows the tile's own settings again.

For the target desk, the grid row is:

```
[ MacBook-Air #1 ] [ Windows-PC ] [ MacBook-Air #2 ]
```

### Rejected alternative: rearrange the Mac displays

A change with no code is possible. Arrange the external monitor to the left of the built-in display in macOS, and link the Mac to both sides of Windows in a hand-written config file. Each Windows edge then enters the correct Mac display.

This fork does not use that approach, for three reasons:

- On the Mac's own trackpad, the cursor moves the wrong way between the two displays.
- The right edge of the external monitor wraps to the far left built-in display.
- The GUI layout editor cannot express the same computer on two sides, so the config must be edited by hand.

## Problem 2: games lose the cursor

When a game runs full screen on Windows, the cursor can hit a screen edge and jump to the Mac. Today the only guard is a manual one. **Scroll Lock** toggles `Server::m_lockedToComputer`.

### Behavior after the change

The server locks the cursor to Windows when all of these are true:

- The cursor is on Windows. The auto-lock never holds the cursor on the Mac.
- The foreground app is a game by the rules in the decision table that follows.

| Foreground app | Result |
| --- | --- |
| In the **Never lock** list | No lock |
| In the **Always lock** list | Lock |
| Covers its whole monitor (full screen or borderless) | Lock |
| Anything else | No lock |

The **Never lock** list starts with the common browsers and video players: `chrome.exe`, `msedge.exe`, `firefox.exe`, `brave.exe`, `opera.exe`, `vlc.exe`, and `mpv.exe`. Full-screen YouTube in a browser therefore does not lock the cursor.

**Scroll Lock** still works as a manual override. The lock is on while either source holds it, so Scroll Lock locks the cursor at any time but cannot release a lock that a game holds.

A window that covers its monitor and whose exe name cannot be read, such as a game protected by its anti-cheat, still locks. The reason then reads `game: unknown app`.

### Data shape

The lock becomes two sources instead of one boolean:

```cpp
struct CursorLock {
  bool manual = false;                 // toggled by Scroll Lock
  std::optional<std::string> autoGame; // exe name while a game holds the lock
  bool active(bool onPrimary) const { return manual || (onPrimary && autoGame.has_value()); }
};
```

`Server::isLockedToComputerServer()` returns `CursorLock::active(m_active == m_primaryClient)`. The rule that the auto source only counts on the primary lives in the type, so a unit test covers it without a running server.

`CursorLock` and the decision table, `gameHoldingLock`, live in `src/lib/server/GameLock.h`. Both are plain functions of their inputs, so unit tests run them on any platform.

### Detection on Windows

`MSWindowsForegroundWatcher` in `src/lib/platform/` watches the foreground window with `SetWinEventHook(EVENT_SYSTEM_FOREGROUND)`. It also hooks `EVENT_OBJECT_LOCATIONCHANGE` for the process that owns the foreground window, so a game that switches between windowed and full screen is seen without a change of foreground. For each change, the class does these steps:

1. Skip the shell windows `Progman` and `WorkerW`.
2. Read the exe name with `GetWindowThreadProcessId` and `QueryFullProcessImageNameW`. A store app's window sits inside a frame window that belongs to `ApplicationFrameHost.exe`. For that frame, the name comes from the child window of class `Windows.UI.Core.CoreWindow` that another process owns, so the lists match the app's own exe.
3. Compare the window rectangle with the monitor rectangle from `MonitorFromWindow` and `GetMonitorInfoW`. A maximized window with a title bar does not count, because over an auto-hidden taskbar it reaches every edge of the monitor.
4. Report the exe name and whether the window covers its monitor, when either changed.

The watcher reports facts and does not apply the decision table. The platform library does not link the server library, so `ServerApp` applies `gameHoldingLock` to each report and calls `Server::setAutoGameLock`. The hooks are out of context, so Windows delivers them to the thread that set them while it pumps messages. That thread is the server's main thread, which runs the event queue, so the watcher needs no thread of its own.

The two lists live in the settings keys `server/gameLockNever` and `server/gameLockAlways`. The **Game Lock** row of the main window, shown on Windows only, opens a dialog that edits them, one app per row. `ServerApp` reads them through `Settings::value` when the server starts. A server that disables the lock to computer ignores the game lock too.

### Lock indicator

The lock state shows in two places only. Nothing appears over the screen.

- The tray icon changes to a locked variant while the lock is on.
- The main window shows **Cursor locked** and what holds it, for example `Held by League of Legends`.

The GUI learns the lock state from the core log. `Server::publishCursorLock` writes one line when the server starts and one each time the lock or its reason changes:

- `cursor locked to current computer (game: valorant.exe)`
- `cursor locked to current computer (manual)`, which also covers the default lock state
- `cursor unlocked from current computer`

`parseCursorLockLine` in `src/lib/gui/core/CursorLockStatus.h` reads these lines, and `MainWindow` updates the tray icon and the main window from it.

In service mode the GUI follows the daemon's log file from its end, so a core that was already running may hold a lock that only earlier lines tell of. When the GUI starts to follow the file and its core is a server in state Started, `recoverCursorLock` takes the state from the last lock line of the current run. Every core process logs `starting core` from `App::run` when it starts, so a lock line before the last such line belongs to an earlier run and is ignored. The server logs its lock state once when it starts, so the current run always has a lock line after its `starting core` line. `lastCursorLockInLog` reads the whole log file, at most its last 2 MiB, from the end back to the first lock line or `starting core` line. The daemon renames a log over 1 MiB to `<log>.1` and starts a new file, so when the whole current file has neither line, the search goes on from the end of `<log>.1`. A client core, or a core the GUI does not show as running, recovers nothing. When the run started before `<log>.1` began, the GUI shows no lock until the next change. A `starting core` line that arrives while the GUI follows the file also clears the indicator, because the run that held the lock has ended. The GUI shows no lock while the core is not running. The lines are INFO lines, so a log level that hides INFO lines, such as Warning, also hides the indicator.

## Build and delivery

The Windows PC runs the server, so both changes need a Windows build. The fork's GitHub Actions workflows build the Windows installer and the macOS app. The Mac also needs the new client for the split displays feature, because the client sends `DDSP`.

## Order of work

1. Split displays: protocol message, Mac client sender, server routing, and unit tests for edge routing.
2. Split displays: layout editor **Display** setting.
3. Game lock: `CursorLock` model and the Windows detector.
4. Game lock: settings lists, tray icon, and main window.
