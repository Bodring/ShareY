<p align="center">
  <img src="src/ShareY.svg" alt="" width="88" height="88">
</p>
<h1 align="center">ShareY</h1>
<p align="center">
  Screenshots, annotations, text recognition and screen recording for Windows and macOS
</p>
<p align="center">
  <strong>English</strong> · <a href="README.ru.md" lang="ru">Русский</a>
</p>

I built ShareY because I often need just one part of my screen and an arrow pointing at it. I select the area, mark what matters and paste the result into a chat. When a screenshot leaves out a step, I can record a GIF or an MP4 instead.

## Downloads

| Release | Windows x64 | macOS 15 or later |
| --- | --- | --- |
| [**0.8.1 · Latest**](https://github.com/Bodring/ShareY/releases/tag/v0.8.1-preview) | [Installer](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-Setup-x64.exe) · [Portable](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-Portable-x64.7z) | [Universal (Intel + Apple Silicon)](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-macOS-universal.zip) · [Apple Silicon only](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-macOS-arm64.zip) |
| [**0.5.16 · Previous**](https://github.com/Bodring/ShareY/releases/tag/v0.5.16-preview) | [Installer](https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Setup-x64.exe) · [Portable](https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Portable-x64.7z) | Windows only |

On a Mac, choose **Universal** if you're unsure which chip you have. Both downloads are signed ad hoc and haven’t been notarized by Apple, so macOS may block the first launch. [Setup and permissions](#first-run)

Verify your download with the SHA-256 checksums for [Windows and themes](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-SHA256.txt) or [macOS](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-macOS-SHA256.txt).

## Windows and macOS

| Windows · Gallery | macOS · Capture |
| --- | --- |
| [![Windows gallery with a photo of Moraine Lake selected for text recognition](docs/demo/gallery.png)](docs/demo/gallery.png) | [![ShareY on macOS with region, window and display capture options and sample files](docs/demo/macos/capture.png)](docs/demo/macos/capture.png) |

<details>
<summary><strong>See the annotation toolbar and recording controls on both platforms</strong></summary>

| Windows | macOS |
| --- | --- |
| [![Arrange annotation tools on Windows](docs/demo/toolbar.png)](docs/demo/toolbar.png) | [![Customize the toolbar on macOS in light mode](docs/demo/macos/toolbar.png)](docs/demo/macos/toolbar.png) |
| [![Choose frame rate and output size for MP4 and GIF on Windows](docs/demo/recording.png)](docs/demo/recording.png) | [![Start an MP4 or GIF recording on macOS](docs/demo/macos/recording.png)](docs/demo/macos/recording.png) |

</details>

## From a screenshot to a message

Here's how I'd show someone where to meet by the lake. I draw a circle around the spot, point to it with an arrow and add a label. I can still move the arrow or change the wording before I press **Enter**.

[![Windows annotation editor with a circle, arrow and meeting point label on a photo of Moraine Lake](docs/demo/editor.png)](docs/demo/lake.png)

- **Windows** — Press **Ctrl + Print Screen** and drag. For a quick capture, release the mouse. To annotate, hold **Space** as you release it.
- **Mac** — Press **Control + Shift + 1** and drag. Press **A** for an arrow or **T** for text. Press **Enter** to finish.
- **Need the words in the image?** Select a screenshot in the gallery and press **Ctrl + T** on Windows or **⌘T** on Mac. Text recognition runs on your computer. [See the text ShareY read from the lake photo](docs/demo/ocr.png).

By default, screenshots stay on your computer. You can [choose where to save them](docs/demo/storage.png) and decide whether to copy them to the clipboard.

## Default shortcuts

| Action | Windows | macOS |
| --- | --- | --- |
| Select a region | Ctrl + Print Screen | Control + Shift + 1 |
| Capture the active window | Alt + Print Screen | Control + Shift + 2 |
| Capture a display | Print Screen | Control + Shift + 3 |
| Record MP4 | Shift + Print Screen | Control + Shift + 4 |
| Copy text from the last saved screenshot¹ | Ctrl + Shift + 5 | Control + Shift + 5 |
| Record GIF | Ctrl + Shift + Print Screen | Control + Shift + 6 |
| Pick a color | Ctrl + I | Control + Shift + 7 |
| Capture the same region again¹ | Ctrl + Shift + 8 | Control + Shift + 8 |

¹ I added these two shortcuts in 0.8.1.

When recording MP4 in 0.8.1, you can turn on the microphone and system audio separately. Both are off by default.

## Working on both platforms

In 0.8.1, I can save an editable [`.sharey` project](docs/projects.md) with **Ctrl + S** on Windows or **⌘S** on Mac and finish it on the other computer.

**A project includes the entire original screenshot**, even outside the crop and under blurred areas. When I share the finished image, I export a PNG and check it first.

To carry over 37 settings, export `ShareY-Settings.ini` under **General** and import it on the other computer. Folders, custom shortcuts, account details and history stay local. [Settings reference](docs/settings-ini.md)

## Appearance

You can mix palettes, typefaces, icons and button shapes. Here are two of the [six downloadable themes](docs/appearance/README.md).

| Gruvbox · Ubuntu Mono · Retro 16 | Rosé Pine Dawn · Inter · Line icons |
| --- | --- |
| [![Dark Gruvbox theme with pixel icons](docs/appearance/gruvbox.png)](docs/appearance/gruvbox-window.png) | [![Light Rosé Pine Dawn theme with round buttons](docs/appearance/rose-pine-dawn.png)](docs/appearance/rose-pine-dawn-window.png) |

## First run

**Windows** — Quit any running copy from the tray. Choose a new or empty folder in the installer. For the portable version, extract the entire `ShareY` folder and run `ShareY.exe` with the `engine` folder beside it. Both editions use `%LOCALAPPDATA%\ShareY`. [Windows guide in Russian](README.txt)

**macOS** — Unzip the download and move ShareY to Applications. To capture the screen, allow ShareY under **System Settings → Privacy & Security → Screen & System Audio Recording**. Restart ShareY if prompted. Closing the window leaves ShareY in the menu bar. [Mac guide in Russian](macOS/README.md)

## How much memory does ShareY use in the tray?

I compared ShareY 0.5.16 with ShareX 22.5.0 on one Windows 11 PC. Across six launches, the median idle working set was **14.74 MiB for ShareY** and **204.19 MiB for ShareX**. This test covers the time spent waiting in the tray. Capture, editing and recording use additional memory.

[Chart](docs/performance/tray.png) · [Method, raw results and scripts](docs/performance/README.md)

## Build from source

The `main` branch contains the Windows and macOS source for ShareY 0.8.1. I kept the original `v0.8.1-preview` tag so existing download links still work.

```sh
git clone https://github.com/Bodring/ShareY.git
cd ShareY
```

**macOS** — Install Xcode Command Line Tools with Swift 6 and the macOS 15 SDK or newer. Run `bash macOS/build.sh` to create `macOS/dist/ShareY.app`.

**Windows x64** — Install PowerShell 7, .NET SDK 10 and LLVM-MinGW. Add `clang`, `clang++`, `windres` and `llvm-objdump` to your PATH. Copy the contents of `ShareY\engine` from the [0.8.1 portable download](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-Portable-x64.7z) into `engine`, then run `.\src\build.ps1` in PowerShell.

[Build checks](docs/native-checks.md) · [Platform differences](docs/feature-matrix.md) · [Detailed guide in Russian](README.ru.md)

## Credits and licenses

ShareY is my independent project. I use components from [ShareX](https://github.com/ShareX/ShareX). The code in `src` and `Browser` is licensed under [GPL-3.0](LICENSE). See [licenses](licenses/), [Fonts](Fonts/) and the individual icon packs for third-party terms.

The Windows examples use photos of Moraine Lake by Garrett Parker (CC0) and the northern lights by vaidyanathan (CC BY-SA 4.0). [Photo credits and reuse terms](licenses/ShareY-examples.txt)
