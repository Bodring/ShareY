<p align="center">
  <img src="src/ShareY.svg" alt="" width="72" height="72">
</p>
<h1 align="center">ShareY</h1>
<p align="center">Screenshots, annotations, text recognition and screen recording for Windows and macOS</p>
<p align="center"><strong>English</strong> · <a href="README.ru.md" lang="ru">Русский</a></p>

<p align="center">
  Tray startup in <strong>56 ms</strong> · <strong>3.19 MiB</strong> of private RAM at idle · <strong>49.91 MiB</strong> unpacked<br>
  <a href="#sharey-vs-sharex-on-windows">See how ShareY compares with ShareX on Windows</a>
</p>

## Download ShareY 1.0.0

| Platform | Download | Requirements |
| --- | --- | --- |
| **Windows x64** | [**Installer EXE** · 17.20 MiB](https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-Setup-x64.exe) | .NET Framework 4.8, current user only |
| **Windows x64** | [**Portable ZIP** · 18.87 MiB](https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-win-x64.zip) | .NET Framework 4.8, no installation |
| **macOS** | [**Universal** · 4.45 MiB](https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-macOS-universal.zip) | macOS 15 or later, Intel and Apple Silicon |
| **macOS** | [**Apple Silicon** · 2.48 MiB](https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-macOS-arm64.zip) | macOS 15 or later, Apple chips only |

[Release notes](https://github.com/Bodring/ShareY/releases/tag/v1.0.0) · [Installer SHA-256](docs/1.0.0/windows-setup.md) · [ZIP checksums](https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-1.0.0-SHA256.txt) · [First run](#first-run) · [All releases](https://github.com/Bodring/ShareY/releases)

| Capture on Windows | Capture on macOS |
| :---: | :---: |
| [![Capture on Windows](docs/1.0.0/windows-capture-dark.png)](docs/1.0.0/windows-capture-dark.png) | [![Capture on macOS](docs/1.0.0/macos-capture.png)](docs/1.0.0/macos-capture.png) |

## ShareY vs ShareX on Windows

In our tests, ShareY took **93.6% less time** to start in the tray and used **95.4% less private RAM** while waiting there. Its unpacked files took up **90.3% less space**. ShareX opened its main window **35 ms sooner** when called from the command line.

| Windows x64 portable | [ShareY 1.0.0](https://github.com/Bodring/ShareY/releases/tag/v1.0.0) | [ShareX 22.5.0](https://github.com/ShareX/ShareX/releases/tag/v22.5.0) |
| :--- | ---: | ---: |
| Start to tray icon | **56 ms** | 884 ms |
| Private RAM in tray | **3.19 MiB** | 70.02 MiB |
| Files after extraction | **49.91 MiB** | 516.67 MiB |
| Open main window via command | 226 ms | **191 ms** |
| Private RAM with window open | **8.89 MiB** | 78.18 MiB |

Time and memory figures are medians from 16 paired runs after warm-up on two Windows Server 2025 machines. The complete portable ZIPs bundle different components. ShareX includes a .NET runtime and OCR models. ShareY uses the system’s .NET Framework 4.8 and Windows OCR.

[Test method, raw data and scripts](docs/1.0.0/windows-comparison.md) · [4K and 8K editor benchmarks](docs/1.0.0/performance.md)

## Mark up a screenshot

To show a friend where to meet, draw a circle around the spot and point to it with an arrow. Add a label, move it if it covers a landmark, then press **Enter** to finish.

[![The ShareY region editor on Windows with a meeting point marked on the shore of Moraine Lake](docs/1.0.0/selection.png)](docs/1.0.0/meeting-point.png)

[See the exported image](docs/1.0.0/meeting-point.png) · [Explore the Windows light theme](docs/1.0.0/windows-capture-light.png)

- **Windows** — Choose **With markup**, or hold **Space** as you release the mouse during a quick capture. Press **A** for an arrow. Open the toolbar settings next to the scale control to change the tools you see.
- **Mac** — Press **Control + Shift + 1** and drag to select a region. Use the arrow keys to adjust the selection by one pixel. Press **Space** for text recognition.
- **Keep editing** — Save a [ShareY project](docs/projects.md) to keep the original image and editable layers. A project includes pixels outside the crop and beneath blurred areas. To share just the result, export an image and check it first.

## Capture, search and record

**Find text and commands.** Grab text from an image, read a QR code, or search commands with **Ctrl + K** on Windows and **⌘K** on Mac. Open the gallery to return to a previous capture.

**Record a clip.** Choose a region or a display, then select MP4 or GIF. For MP4, choose microphone and system audio separately. Windows can copy the finished GIF automatically with its original compression settings. Press **Ctrl + C** on a GIF in the gallery or player to copy it again. For GIFs over 16 MiB, the receiving app must accept pasted files.

| Recording area and audio | Themes and accent colors |
| :---: | :---: |
| [![Recording area and audio](docs/1.0.0/windows-recording-light.png)](docs/1.0.0/windows-recording-light.png) | [![Themes and accent colors](docs/1.0.0/windows-appearance-dark.png)](docs/1.0.0/windows-appearance-dark.png) |

**Make it yours.** Switch between light and dark modes, pick accent colors and icon packs, or adjust button corners on Windows. ShareY supports English, Russian, German, Spanish, French and Simplified Chinese.

## First run

**Windows x64** — Quit the previous copy from its tray menu first. Both downloads require .NET Framework 4.8. The installer and app are unsigned, so Windows may show a warning.

- **Installer EXE** adds ShareY to your Start menu. You can also choose a desktop shortcut. Uninstall from Windows Settings to remove the program and keep your settings and captures.
- **Portable ZIP** runs without installation. Extract the whole ZIP to a new writable folder and launch `ShareY.exe` inside `ShareY 1.0.0`.
- Each copy stores its own settings in `Data` beside the app. Back up your old profile before moving it. [Migration guide in Russian](preview/PREVIEW-RU.txt)
- Global hotkeys start off. Enable them under **Settings → Hotkeys**. Closing the window keeps ShareY in the tray. **Ctrl + Q** exits.

**macOS 15+** — Choose Universal if you are unsure which Mac you have. Unzip the archive and move `ShareY.app` to Applications. The app is signed ad hoc and has not been notarized by Apple. macOS may block the first launch. Allow screen recording in **System Settings → Privacy & Security**. [Mac guide](macOS/README.md)

## Source and verification

[Windows editor benchmarks](docs/1.0.0/performance.md) cover 4K and 8K project loading, saving, dragging and clipboard preparation. They include raw data and cases where memory or CPU use increased.

- **Windows 1.0.0** — [Build the app](preview/framework/README.md) · [Installer source](preview/setup/) · [Developer kit](developer-kit/README.md) · [FFmpeg 9.1 sources and build scripts](https://github.com/Bodring/ShareY/releases/download/v1.0.0/ShareY-FFmpeg-9.1-source.zip)
- **macOS 1.0.0** — The Mac downloads are the unchanged [1.0.0 Mac builds](https://github.com/Bodring/ShareY/releases/tag/v1.0.0-macos-preview). [Verify both packages](macOS/verify-release.sh). The Swift sources in this tag are for 0.8.1. Building them will produce that older version.
- [Project file format](docs/projects.md) · [Previous Windows guide](https://github.com/Bodring/ShareY/blob/7d306c79ef7601f7f9ac4fbe067e135f1e9857c1/README.md) · [Report an issue](https://github.com/Bodring/ShareY/issues/new)

## Credits

ShareY is an independent project that uses components from [ShareX](https://github.com/ShareX/ShareX). See the [GPL-3.0 license](LICENSE), [third-party notices](licenses/), [fonts](Fonts/) and [icon packs](IconPacks/). The example shows Moraine Lake, photographed by Garrett Parker (CC0). [Photo credits](licenses/ShareY-examples.txt)
