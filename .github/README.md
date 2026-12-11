# Seamline

Seamline shares your keyboard, mouse, and clipboard across computers. Split-display layouts let you place each monitor of a remote computer separately. Game Lock keeps the cursor on the gaming display.

Based on [Deskflow](https://github.com/deskflow/deskflow). Seamline keeps the original source history and licenses.

## Download

[Seamline releases](https://github.com/TOX9C/seamline/releases) · [Build from source](../docs/dev/build.md) · [CI](https://github.com/TOX9C/seamline/actions/workflows/continuous-integration.yml)

- **Windows:** Install the MSI for your architecture. You may need the [Microsoft Visual C++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist?view=msvc-170#latest-microsoft-visual-c-redistributable-version). The portable ZIP does not include the service for secure desktops.
- **macOS:** Copy `Seamline.app` to `/Applications`. If macOS blocks the unsigned build, clear the quarantine attribute on that bundle with `xattr -dr com.apple.quarantine /Applications/Seamline.app`. Grant Seamline Accessibility and, when prompted, Local Network access. Seamline uses a different app identity from Deskflow, so existing permissions do not transfer.

On its first run, Seamline imports your Deskflow configuration and TLS identity if it does not already have a profile. Quit Deskflow before running Seamline; they use the same default network port.

## Update

On Windows x64 (MSI) and macOS Apple Silicon, choose **Help → Check for Updates** and click **Update** when it appears. The app verifies the installer, closes, and reopens when the update is installed. Windows may prompt for administrator approval; macOS needs write access to `/Applications/Seamline.app`.

[Continuous builds](https://github.com/TOX9C/seamline/releases/tag/continuous) are prereleases. The updater checks size and SHA-256 against the manifest published by this repository. The manifest is authenticated by HTTPS, not a separate signing key.

## Support

- [Configuration reference](../docs/Configuration.md)
- [Split displays and Game Lock](../docs/fork/split-displays-and-game-lock.md)
- [Seamline issues](https://github.com/TOX9C/seamline/issues)

## Deskflow Contributors

[![Sponsored by Synergy](https://raw.githubusercontent.com/deskflow/deskflow-artwork/b2c72a3e60a42dee793bd47efc275b5ee0bdaa5f/misc/synergy-sponsor.svg)](https://symless.com/synergy)

[Synergy](https://symless.com/synergy) sponsors the Deskflow project by contributing code and providing financial support ([learn more](https://github.com/deskflow/deskflow/wiki/Relationship-with-Synergy)).

Deskflow is made by possible by these contributors.

 <a href = "https://github.com/deskflow/deskflow/graphs/contributors">
   <img src = "https://contrib.rocks/image?repo=deskflow/deskflow"/>
 </a>

## License

This project is licensed under [GPL-2.0](../LICENSE) with an [OpenSSL exception](../LICENSES/LicenseRef-OpenSSL-Exception.txt).
