# Send Mac sound to the main computer

Seamline can play the Mac client’s system sound through the main computer’s default output. The main computer is the Windows PC or Mac with the keyboard and mouse. While streaming, captured sound plays only on the main computer. Leave the Mac’s usual output selected. No BlackHole device or manual volume change is needed. System audio sharing does not open the microphone. You can share a microphone separately, with or without system audio. Neither feature saves recordings.

## Setup

1. Install a build with audio support on both computers. Use macOS 14.2 or later on the sending Mac. Set one server address in **Connection**.
2. On the main computer, enable **Play client audio**. This accepts sound from any approved client in the layout. Both **Encrypt the connection (TLS)** and **Only accept computers I have approved** must be on in advanced settings.
3. On the Mac, enable **Send system audio** and allow system audio recording when macOS asks. Play a song or a video. The Mac shows **Streaming** once the main computer accepts audio.
4. To stop, switch off either control. Changing either setting restarts the connection. **Pause** stops sharing and returns sound to the Mac’s selected output. Sound also returns when the connection closes or the receiver reports a playback failure. **Connect** restores sharing if both switches are still on.

Both switches default to off. The Mac remembers the destination and resumes on reconnect, even when the pointer is on the main computer. Changing the host or switching roles in Connection clears permission to send. A list of fallback addresses cannot receive audio.

## Share a Mac microphone with Windows

1. Install Seamline with protocol 1.12 or later on both computers. Use macOS 14 or later. Choose one main computer in **Connection** and keep TLS and peer approval enabled.
2. On Windows, install [VB-CABLE from VB-Audio](https://vb-audio.com/Cable/) separately and restart Windows as directed by the installer. Check that your regular speakers remain the default playback device. Leave the playback endpoint named **CABLE Input**. Seamline writes microphone audio only to that endpoint.
3. Under **Settings → System → Sound → Input**, open **CABLE Output (VB-Audio Virtual Cable)**. You can rename this recording endpoint **Seamline Microphone**. Pick it as the input in your call or recording app. Leave **Listen to this device** off to avoid hearing yourself.
4. In the Windows quick panel, enable **Receive microphone**. This accepts microphones from approved clients. On the Mac, choose the built-in, external or virtual input under **Share microphone**, switch sharing on and allow microphone access when macOS asks. Mac apps can keep using the same input.
5. Check for **Live** on the Mac and **Live on VB-CABLE** on the PC. Speak and check the input meters on both computers. Turn the system audio volume down to zero and confirm speech still reaches Windows. Pause sharing and verify that the Windows meter stops while the Mac input keeps working.

Both microphone switches default to off. Enabling sharing remembers the device and destination and resumes on reconnect. With both computers updated, switching microphones or toggling either microphone switch keeps the pointer on the same screen and leaves keyboard and system audio sharing connected. Changing the destination or role clears permission to send. If a saved device is unplugged, select another input or plug it back in and toggle **Share microphone** off and on. Seamline never automatically substitutes a different microphone.

If the panel says **Waiting for receiver**, check the Windows switch and both builds. For **Check input and permissions**, check **System Settings → Privacy & Security → Microphone** on the Mac and toggle **Share microphone** off and on. For **Check VB-CABLE**, check that **CABLE Input (VB-Audio Virtual Cable)** is enabled, then toggle **Receive microphone** off and on. Do not use the 16-channel endpoint. Any other apps playing to the same cable will also feed the virtual microphone.

## Adjust the volume

- On the Mac, use **Volume** under **Send system audio** to adjust everything sent from that Mac.
- On the main computer, use **Volume** under **Play client audio** to adjust all incoming streams together.
- To hear a call over music, open **Mixer…** on the sending Mac. Play sound in both apps, leave the call at 100% and turn down the music. **Reset all** returns every app to 100% and leaves both stream sliders alone.

Changes take effect while connected and are saved on each computer. The controls range from 0% (silent) to 100% (original level). Each slider scales the signal it receives, so 50% on both computers gives 25% of the original signal. Leave one at 100% if you prefer to adjust only the other. These controls leave system volume unchanged.

The mixer groups audio by Mac app, including its helper processes. It cannot separate tabs or voices within one app. Audio that macOS cannot associate with an app still follows the stream sliders. A newly started app can briefly play at its original level while Seamline detects it. To stop sharing audio, turn off **Send system audio**. Setting a slider to zero keeps the stream connected.

## Troubleshooting

- **App mixer unavailable** means macOS could not separate the selected apps. The stream volume still works. Seamline retries automatically. If the message persists, open **Mixer…**, choose **Reset all** and try adjusting one playing app at a time.
- **Waiting for playback** means the Mac has no playback offer. Check the switch on the main computer, its security settings and both app versions.
- **Check audio permissions** means capture could not start. Check the system audio recording permission in macOS Privacy & Security, choose stereo at 44.1 or 48 kHz in Audio MIDI Setup and reconnect.
- **Check the other output** means the receiver failed to open or write to its audio device, or stopped acknowledging audio for two seconds. Seamline releases the tap to restore local sound. Check its default output and reconnect. After switching audio hardware, reconnect to pick up the new format.
- On a congested link, sound may skip. Use a local network with about 1.6 Mbit/s available per sending Mac, plus transport overhead.

## Design and implementation

1. Negotiate protocol 1.10 through the existing hello exchange. Older peers keep their existing proxy and receive no audio messages. The primary sends a single `CAOF` offer after admitting the client and sending its options. The offer requires an authenticated TLS listener and local playback consent. The Mac checks its own opt-in, destination and TLS session before creating a tap.
2. Capture the stereo mix with a private Core Audio process tap. Each app with a custom level gets a separate stereo tap, and the main tap excludes those processes. The Mac mixes the taps locally, so app names and individual levels stay on the Mac. `CATapMutedWhenTapped` suppresses local playback only while the tap is being read. It leaves the default output device and volume unchanged. The audio callback converts float samples into a fixed ring of 10 ms packets. The protocol thread drains it. It never writes to a socket from the audio callback.
3. Carry `DAUD` on the same encrypted connection. Each payload contains interleaved signed 16-bit little-endian stereo PCM. The outer packet size determines the rate. Only 1,764 bytes (44.1 kHz) or 1,920 bytes (48 kHz) are accepted. There is no additional port, codec or discovery service.
4. The receiver opens the default output when the first packet arrives, acknowledges handled packets with `CAAK` and sends `CAST` on output failure. Windows waveOut starts with six packets (60 ms) and can hold twelve. If the output runs dry, it refills to six packets before restarting. The two sound cards run on separate clocks, so Windows also shortens or lengthens packets by one frame when the average queue drifts. macOS Audio Queue Services starts with three packets and can hold six. Capture has a six-packet limit. Up to 30 packets (300 ms) can await acknowledgement, because other traffic can delay acknowledgements while audio still arrives on time. When a queue fills, Seamline drops audio to keep input responsive. TCP retransmissions can still delay delivery.
5. The connection owns the tap, timer and output buffers. Disconnecting releases them. Test the proxies with synthetic PCM and injected audio devices, then check actual permissions, audible playback, pause, reconnect and pointer movement on two machines.

Protocol 1.12 adds a separate microphone offer (`CMOF`), 10 ms packets (`DMIC`), acknowledgements (`CMAK`) and a stop signal (`CMST`). AVFoundation captures only the selected device, converts to 48 kHz mono and duplicates the samples into the stereo transport. A separate buffer and acknowledgement window keep the microphone independent of the app mixer and both system audio sliders. Windows uses shared-mode WASAPI to open the stereo VB-CABLE endpoint. If that endpoint fails, microphone sharing stops without redirecting speech to a default output. Both audio streams together use about 3.1 Mbit/s before transport overhead.

## Two-computer check

With both switches off, verify input sharing and local Mac sound. Enable only one switch and verify that sound stays local. Enable both, play left and right channel test tones, and check that the channels are audible on the main computer and silent on the Mac. Move the pointer across displays while playing. Pause, reconnect, then disable playback. Check that sound returns to the Mac on pause and when playback is disabled. Verify that reconnecting with both switches on sends sound exclusively to the main computer and that input sharing still works. Repeat with capture permission denied and with an older peer.
