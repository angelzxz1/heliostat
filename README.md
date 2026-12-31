# Heliostat

[Español](README.es.md)

A virtual studio rack for Windows. Build a chain from 27 effects that look and work like real rack gear. Use it as a standalone app or as a plug-in in your DAW (VST3 or CLAP). Every effect also comes as its own plug-in.

![Heliostat with its patchbay and a rack open](docs/screenshot.png)

## What it does

- **27 racks:** compressors, limiter, EQs, reverb, delay, modulation, amp modeler, drive, pitch correction, harmonizer, noise reduction and more.
- **Patchbay:** up to 16 racks in a chain, with an optional split into two parallel paths (8 racks per path) and a mixer to join them.
- **Presets:** 9 factory chains and 138 rack presets, plus your own.
- **Amp models:** loads NAM (`.nam`) captures and cabinet impulse responses. None are included.
- **Live use:** the app supports ASIO drivers, with mono or stereo input and output.
- **Single plug-ins:** each of the 27 racks on its own, with the same sound and presets as in the full rack.
- **Undo and redo** for every change.

The interface is in **English and Spanish**, including the labels on the racks. It starts in your Windows language; to change it, click the Heliostat name (or SETTINGS in a single plug-in) and pick ENGLISH or ESPAÑOL.

## Install

There is no installer. Download `Heliostat-<version>-Windows.zip` from the Releases page, unzip it and copy what you want. You need 64-bit Windows 10 (1809 or later) or Windows 11.

| File | Where it goes |
|---|---|
| `Heliostat.exe` | Anywhere. It runs from any folder. |
| Files in `VST3` | `C:\Program Files\Common Files\VST3` |
| Files in `CLAP` | `C:\Program Files\Common Files\CLAP` |

"Heliostat" is the full rack; "Heliostat Solstice" and the rest are single effects. Then rescan plug-ins in your DAW. There are no AAX or AU versions yet.

The files aren't signed yet, so Windows may warn you before opening the app. The interface needs [Microsoft Edge WebView2](https://developer.microsoft.com/microsoft-edge/webview2/#download-section), which Windows 11 and most Windows 10 PCs already have.

**Start with the volume low.** A microphone near speakers can cause loud feedback.

## Build it yourself

You need Visual Studio 2022 with C++, Node 20 or later, and Git Bash.

```bash
bash scripts/fetch-deps.sh
cd ui && npm ci && cd ..
powershell -ExecutionPolicy Bypass -File packaging/build.ps1
```

This builds the app and all the plug-ins, runs the tests and creates the zip files in `dist/`. See the [development notes](docs/DEVELOPMENT.md) for the details.

## Author and license

Created and maintained by **Angel Zuniga**. Questions and problems: contact@thedawnproject.app

Copyright (C) 2026 Angel Zuniga

Heliostat is free software: you can redistribute it and/or modify it under the terms of the GNU Affero General Public License, version 3, as published by the Free Software Foundation. It comes with no warranty. See [LICENSE](LICENSE) and the [terms of use](packaging/terms/TERMS-en.txt) ([español](packaging/terms/TERMS-es.txt)). The licenses of the components it uses are in [THIRD-PARTY-NOTICES.txt](packaging/THIRD-PARTY-NOTICES.txt).

ASIO and VST are trademarks of Steinberg Media Technologies GmbH.
