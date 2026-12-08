# ArpeTechDrumsVST Pro

**Techno and trance drum machine: 16 pads, 1200 synthesized sounds and 100 presets, as a VST3 instrument and a standalone application for Windows.**

[![Download](https://img.shields.io/badge/Download-latest%20release-ffb347)](https://github.com/MetaGLSL3/ArpeTechDrumsVSTPro/releases/latest)
![Format](https://img.shields.io/badge/Format-VST3%20%7C%20Standalone-5bc8ff)
![Price](https://img.shields.io/badge/Price-Free-b8f26b)

![ArpeTechDrumsVST Pro main window](docs/images/main_window.png)

## Features

**Sounds**
- 1200 factory sounds in 12 categories, all synthesized by the project's own code
- Your own WAV, AIFF and FLAC files by drag and drop
- 100 presets across 20 techno and trance styles
- Smart Kit builds a new kit and tunes the sub to the kick

**Sequencer**
- 16 patterns, 16 tracks, up to 64 steps per track
- Velocity, probability, micro timing, ratchets, conditions and parameter locks
- Per-track length, rate and direction, Euclidean fill, song mode

**Mixing**
- Filter, drive and crush per pad
- Tempo-synced delay, reverb, rumble bass, kick ducking
- Master EQ, glue compressor, saturation and limiter
- Main output plus 8 aux outputs

**Connections**
- Host sync, MIDI in, MIDI out, MIDI learn, MIDI clock
- MIDI drag to your DAW, WAV export with stems in the standalone application
- ASIO, Windows Audio and DirectSound in the standalone application

## Screenshots

![Mixer](docs/images/mixer.png)

Level, pan, mute and solo for every pad.

![Effects](docs/images/effects.png)

Delay, reverb, rumble and master processing.

![Preset browser](docs/images/browser.png)

Search presets by name, style or tag, and keep favourites.

![Visual](docs/images/visual.png)

A tunnel that reacts to the music.

## Download and install

1. Download `ArpeTechDrumsVSTPro-1.0.0-Setup.exe` from the [latest release](https://github.com/MetaGLSL3/ArpeTechDrumsVSTPro/releases/latest).
2. Run it and choose the VST3 plug-in, the standalone application or both.
3. Start the application, or rescan the plug-ins in your DAW.

| Item | Location |
|---|---|
| VST3 plug-in | `C:\Program Files\Common Files\VST3` |
| Standalone application | `C:\Program Files\MetaGLSL\ArpeTechDrumsVST Pro` |
| Factory sounds and presets | `C:\ProgramData\MetaGLSL\ArpeTechDrumsVST Pro` |

**Windows SmartScreen.** The installer is not code signed, so Windows may show a warning. Click **More info**, then **Run anyway**.

**Check the download.** In PowerShell, run the command below and compare the result with the SHA-256 published in the release notes.

```
Get-FileHash .\ArpeTechDrumsVSTPro-1.0.0-Setup.exe -Algorithm SHA256
```

## System requirements

| | |
|---|---|
| System | Windows 10 (1607 or later) or Windows 11, 64-bit |
| Plug-in host | Any VST3 host |
| Disk space | About 350 MB |
| Graphics | OpenGL 3.2 for the visual view only |

## Quick start

**In a DAW:** load ArpeTechDrumsVST Pro on an instrument track, pick a preset with the arrows and press play in your DAW.

**Standalone:** start the application, open **Audio and MIDI** to choose your driver, pick a preset and press **Play**.

## Documentation

- [User manual](docs/UserManual.md)
- [DAW setup](docs/DawSetup.md)
- [Factory sound list](docs/SoundList.md)
- [Changelog](CHANGELOG.md)

## Free of charge

ArpeTechDrumsVST Pro is free. The music you make with it is yours.

## License

You may use and share the software free of charge, and you must keep the owner's name and notices. You may not sell it. See [LICENSE](LICENSE) and [NOTICE](NOTICE).

VST is a registered trademark of Steinberg Media Technologies GmbH.

ASIO is a trademark of Steinberg Media Technologies GmbH, registered in Europe and other countries.

## Building from source

Requirements: Visual Studio with C++, CMake 3.22 or later and Python 3. JUCE and Catch2 are downloaded by CMake.

```
cmake --preset release
cmake --build --preset release --parallel
ctest --preset release
python Scripts/check_comments.py
python Scripts/validate_plugin.py --vst3-sdk <path to the VST3 SDK>
```

JUCE is subject to its own license. Anyone who builds or distributes this software must comply with the JUCE license that applies to them.

Copyright (c) 2026 Patrick JAILLET - MetaGLSL
