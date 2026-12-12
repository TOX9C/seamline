# Use a Mac Kanata layout with a Windows keyboard

When the pointer is on a Mac display, Seamline can send the physical positions of Windows keys to Kanata on the Mac. The Mac layout decides what tapping, holding and combining keys means. For example, a layout can turn a Caps tap into Escape and Caps held with 3 into Shift + Control + Option + Command + 3. Right Alt arrives at the layout as Right Option. The two Windows keys arrive as left and right Command.

## Setup

1. Install Seamline builds with protocol 1.11 support on both computers. Keep TLS enabled and require approved computers on the Windows server.
2. On the Mac, create `kanata.ini` beside `Seamline.conf`, normally in `~/Library/Seamline/`. Match the server address and port in Connection and supply an absolute path to a trusted, readable Kanata layout. For example, if the Windows address is `192.168.1.20`, use the following file.

   ```ini
   [General]
   server=192.168.1.20
   port=24800
   config=/Library/Application Support/kanata/kanata.kbd
   ```

3. Reconnect the Mac. Look for `requesting physical keyboard input for Kanata` in its log. On the Windows side, `physical keyboard input enabled` confirms the switch when entering the Mac. If the profile is absent, the address differs, the layout fails to load at connection time or either peer uses an older protocol, ordinary translation stays in effect.
4. To disable the feature, rename or remove `kanata.ini` and reconnect. The running Mac keyboard service needs no changes.

Only enable this for a trusted server. A layout with `danger-enable-cmd yes` can run its configured commands as the Mac user when the remote keyboard triggers them. The profile and commands stay on the Mac.

## Scope

Seamline embeds Kanata 1.11.0 for the remote keyboard. The local keyboard service can use the same layout file. Each engine has its own held keys and layers. Returning to Windows or disconnecting releases held remote outputs and drops pending taps. The remote layout starts fresh on the first key after reentry. Moving directly between two displays of the same Mac keeps the layout active.

Standard typing keys, modifiers, arrows, keypad positions and F1 through F20 use physical input. The Windows hook preserves the extended scan bit and skips character translation for these keys. Windows and Seamline can still reserve shortcuts. Scroll Lock, media keys and unknown positions use ordinary Seamline handling. Physical events go only to the focused client and bypass keyboard broadcasting and Seamline modifier remapping. Mouse sharing is unchanged.

The embedded engine posts keyboard output through Seamline's existing macOS event path. It does not create a virtual keyboard device. Layout actions that emit mouse, arbitrary Unicode, raw code or consumer media events are unsupported by this backend.

## Development and checks

Native Mac builds require a recent stable Rust toolchain with Cargo. CMake builds the pinned static library with `cargo build --release --locked`. Configure with `-DSEAMLINE_KANATA=OFF` to omit the engine. Windows builds require no Rust toolchain.

The Mac requests physical input with `CKAN` before `DINF` in the protocol 1.11 handshake. Each `DKAN` packet carries a USB keyboard page 7 usage and a down flag, one byte each. Repeated presses of a held key become Kanata repeats. The receiver rejects events outside a focused, opted-in session.

Run `PhysicalKeyboardTests` for scan codes, protocol, layout and cleanup checks. The layout test accepts `SEAMLINE_TEST_KBD` for a compatible trusted layout. Its callback records output without posting keys to apps. Layout command actions can still execute. `SplitDisplaySwitchTests` covers focus transitions on a split desktop.

For a live check, try both Mac displays, tap and hold Caps, test the screenshot chord and hold Right Alt for dictation. Move back to Windows with a modifier held and verify it is released on the Mac. Reconnect and repeat.
