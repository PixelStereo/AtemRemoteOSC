<div align="center">

# ATEMREMOTEOSC

### Your ATEM switcher, on every controller you own.

Drive Blackmagic ATEM switchers from TouchOSC, Max, QLab, Companion or any OSC software.<br>
Every address answers back with its value. Free and open source, for macOS and Windows.

</div>

<p align="center">
  <img src="docs/screenshot.png" alt="AtemRemoteOSC" width="85%">
</p>

## Download

<div align="center">

<!-- release-downloads:start -->
**LATEST VERSION · [v5.0.12](https://github.com/PixelStereo/AtemRemoteOSC/releases/tag/v5.0.12)**

[![macOS Apple Silicon](https://img.shields.io/badge/macOS-Apple_Silicon-6b7787?style=for-the-badge&logo=apple&logoColor=white&labelColor=1a1c20)](https://github.com/PixelStereo/AtemRemoteOSC/releases/download/v5.0.12/AtemRemoteOSC-macos-arm64-v5.0.12.zip)&nbsp;&nbsp;[![macOS Intel](https://img.shields.io/badge/macOS-Intel-515b69?style=for-the-badge&logo=apple&logoColor=white&labelColor=1a1c20)](https://github.com/PixelStereo/AtemRemoteOSC/releases/download/v5.0.12/AtemRemoteOSC-macos-x64-v5.0.12.zip)&nbsp;&nbsp;[![Windows Installer](https://img.shields.io/badge/Windows-Installer-2b6fb6?style=for-the-badge&logo=windows&logoColor=white&labelColor=1a1c20)](https://github.com/PixelStereo/AtemRemoteOSC/releases/download/v5.0.12/AtemRemoteOSC-windows-x64-v5.0.12-Setup.exe)
<!-- release-downloads:end -->

</div>

## Run your switcher your way

- **🎚 The whole switcher**: program and preview, transitions, keyers, SuperSource, audio and Fairlight, MultiView, macros, recording, streaming, camera control.
- **⏱ Slow, beautiful transitions**: any length, with easing, far beyond the switcher's 10 seconds.
- **🔁 Feedback everywhere**: every change on the switcher comes back as OSC, so your buttons and faders stay true.
- **🔍 Nothing to type**: with OSCQuery, sliders, ranges and live values appear by themselves, update over WebSocket and write back through the same connection.
- **🧩 Several switchers at once.**

## Quick start

1. Install **ATEM Software Control** from Blackmagic Design: AtemRemoteOSC talks to the switcher through the library it installs.
2. Download and open AtemRemoteOSC (on macOS, the first time: Control-click the app, **Open**). Add your switcher's IP address and press **Connect**.
3. Send OSC to the computer on UDP port **3333**, for example `/atem/me/1/transition/auto`.
4. Receive the feedback on the port set in the app (**53000** by default).

Every address is listed in the [reference](docs/reference.md) and on the app's *Addresses* page.

## Build

```sh
./build.sh
```

Needs Qt 6, CMake 3.21 or later and a C++17 compiler. The Blackmagic SDK headers are in `sdk/`. Push a tag such as `v5.1.0` to publish the macOS and Windows downloads through GitHub Actions.

## Test OSC locally

Run the application executable with `--check-osc` to check OSC without opening its window. On macOS, the executable is inside the `.app` bundle under `Contents/MacOS`. The command prints a summary and exits with a nonzero status if any check fails.

To run the full suite from a checkout with its submodules initialized, use the same commands as GitHub Actions.

```sh
cmake -S . -B build/osc-test
cmake --build build/osc-test --config Release
ctest --test-dir build/osc-test -C Release -V
```

The address test expands the registry for a simulated ATEM, sends one typed OSC datagram per address over loopback UDP, and reports the writable and read-only counts. It checks dispatcher acceptance for commands and confirms that writes to feedback addresses are rejected. The suite also checks representative backend calls, feedback and OSCQuery responses. You can run it on a machine connected to a live switcher because the test uses its own ephemeral UDP port and simulated backend.

## Thanks

AtemRemoteOSC grew from [atemOSC](https://github.com/SteffeyDev/atemOSC), created by Daniel Büchele and maintained for years by Peter Steffey and many contributors. It is not meant to belittle their work, only to offer a different alternative, rewritten in Qt. Peter now sells atemOSC 5 at [atemosc.com](https://www.atemosc.com): please support him.

A young project: tell us what breaks. Built by [Pixel Stereo](https://pixelstereo.com).

## License

AGPL-3.0, see [LICENSE](LICENSE). The Blackmagic ATEM Switchers SDK headers in `sdk/` keep their own license notices.

