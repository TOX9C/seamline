# Send Mac sound to the main computer

Seamline can play the Mac client’s system sound through the main computer’s default output. The main computer is the Windows PC or Mac with the keyboard and mouse. While streaming, captured sound plays only on the main computer. Leave the Mac’s usual output selected. No BlackHole device or manual volume change is needed. Seamline does not open the microphone, capture the screen or save recordings.

## Setup

1. Install a build with audio support on both computers. Use macOS 14.2 or later on the sending Mac. Set one server address in **Connection**.
2. On the main computer, enable **Play client audio**. This accepts sound from any approved client in the layout. Both **Encrypt the connection (TLS)** and **Only accept computers I have approved** must be on in advanced settings.
3. On the Mac, enable **Send system audio** and allow system audio recording when macOS asks. Play a song or a video. The Mac shows **Streaming to** once the main computer accepts audio.
4. To stop, switch off either control. Changing either setting restarts the connection. **Pause** stops sharing and returns sound to the Mac’s selected output. Sound also returns when the connection closes or the receiver reports a playback failure. **Connect** restores sharing if both switches are still on.

Both switches default to off. The Mac remembers the destination and resumes on reconnect, even when the pointer is on the main computer. Changing the host or switching roles in Connection clears permission to send. A list of fallback addresses cannot receive audio.

## Adjust the volume

- On the Mac, use **Volume** under **Send system audio** to adjust everything sent from that Mac.
- On the main computer, use **Volume** under **Play client audio** to adjust all incoming streams together.
- To hear a call over music, open **App mixer** on the sending Mac. Play sound in both apps, leave the call at 100% and turn down the music. **Reset all** returns every app to 100% and leaves both stream sliders alone.

Changes take effect while connected and are saved on each computer. The controls range from 0% (silent) to 100% (original level). Each slider scales the signal it receives, so 50% on both computers gives 25% of the original signal. Leave one at 100% if you prefer to adjust only the other. These controls leave system volume unchanged.

The mixer groups audio by Mac app, including its helper processes. It cannot separate tabs or voices within one app. Audio that macOS cannot associate with an app still follows the stream sliders. A newly started app can briefly play at its original level while Seamline detects it. To stop sharing audio, turn off **Send system audio**. Setting a slider to zero keeps the stream connected.

## Troubleshooting

- **App mixer unavailable** means macOS could not separate the selected apps. The stream volume still works. Seamline retries automatically. If the message persists, open **App mixer**, choose **Reset all** and try adjusting one playing app at a time.
- **Waiting for playback** means the Mac has no playback offer. Check the switch on the main computer, its security settings and both app versions.
- **Check audio permissions** means capture could not start. Check the system audio recording permission in macOS Privacy & Security, choose stereo at 44.1 or 48 kHz in Audio MIDI Setup and reconnect.
- **Check the other output** means the receiver failed to open or write to its audio device, or stopped acknowledging audio for two seconds. Seamline releases the tap to restore local sound. Check its default output and reconnect. After switching audio hardware, reconnect to pick up the new format.
- On a congested link, sound may skip. Use a local network with about 1.6 Mbit/s available per sending Mac, plus transport overhead.

## Design and implementation

1. Negotiate protocol 1.10 through the existing hello exchange. Older peers keep their existing proxy and receive no audio messages. The primary sends a single `CAOF` offer after admitting the client and sending its options. The offer requires an authenticated TLS listener and local playback consent. The Mac checks its own opt-in, destination and TLS session before creating a tap.
2. Capture the stereo mix with a private Core Audio process tap. Each app with a custom level gets a separate stereo tap, and the main tap excludes those processes. The Mac mixes the taps locally, so app names and individual levels stay on the Mac. `CATapMutedWhenTapped` suppresses local playback only while the tap is being read. It leaves the default output device and volume unchanged. The audio callback converts float samples into a fixed ring of 10 ms packets. The protocol thread drains it. It never writes to a socket from the audio callback.
3. Carry `DAUD` on the same encrypted connection. Each payload contains interleaved signed 16-bit little-endian stereo PCM. The outer packet size determines the rate. Only 1,764 bytes (44.1 kHz) or 1,920 bytes (48 kHz) are accepted. There is no additional port, codec or discovery service.
4. The receiver opens the default output lazily using Windows waveOut or macOS Audio Queue Services. It primes three packets, acknowledges each handled packet with `CAAK` and sends `CAST` on output failure. Capture, unacknowledged data and playback each have a six-packet limit. Overload drops packets. TCP retransmissions can still delay delivery.
5. The connection owns the tap, timer and output buffers. Disconnecting releases them. Test the proxies with synthetic PCM and injected audio devices, then check actual permissions, audible playback, pause, reconnect and pointer movement on two machines.

## Two-computer check

With both switches off, verify input sharing and local Mac sound. Enable only one switch and verify that sound stays local. Enable both, play left and right channel test tones, and check that the channels are audible on the main computer and silent on the Mac. Move the pointer across displays while playing. Pause, reconnect, then disable playback. Check that sound returns to the Mac on pause and when playback is disabled. Verify that reconnecting with both switches on sends sound exclusively to the main computer and that input sharing still works. Repeat with capture permission denied and with an older peer.
