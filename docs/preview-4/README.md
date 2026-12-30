# ShareY 1.0.0 Preview 4 · Update 7

[Windows x64 · 18.83 MiB](https://github.com/Bodring/ShareY/releases/download/v1.0.0-windows-preview.4.7/ShareY-Preview-1.0.0-4-win-x64.zip) · [SHA-256](https://github.com/Bodring/ShareY/releases/download/v1.0.0-windows-preview.4.7/ShareY-1.0.0-Preview-4-Update-7-SHA256.txt) · [Release notes](https://github.com/Bodring/ShareY/releases/tag/v1.0.0-windows-preview.4.7) · [Справка на русском](../../preview/PREVIEW-RU.txt)

**Windows x64, .NET Framework 4.8.** Extract the full ZIP into a new writable folder and open `ShareY Preview.exe`. This portable preview is unsigned. It keeps its own settings in `Data` beside the executable. The stable [Windows 0.9.0 release](https://github.com/Bodring/ShareY/releases/tag/v0.9.0) remains available separately.

**Перед обновлением** закройте другую копию Preview 4 через **Ctrl + Q**. Сохраните её папку вместе с `Data`. В Update 5 выключите автоочистку, поскольку она могла затронуть избранное. Переносите только [перечисленные файлы](../../preview/PREVIEW-RU.txt), без журналов и очередей. Папка изображений по умолчанию общая для копий Preview 4. Её можно изменить в разделе «Файлы и папки».

**Upgrading an earlier Preview 4 build?** Quit it with **Ctrl + Q** and back up its folder. Keep cleanup disabled in Update 5 because it could affect favorites. Start with a new folder. Do not copy old cleanup logs, cleanup queues or upload queues. Preview 4 copies share a default image directory. Choose a separate one under Files and folders for isolated testing.

## Capture and recording

![Capture window with region, active window and display controls](capture.png)

Select an area freely. Hold **Space** as you release the mouse to open markup. **Ctrl + K** searches commands, settings and files. The gallery supports favorites, collections and dragging files into other applications. When sharing a cropped or redacted image, export the finished picture. A project can include the original image.

| Recording profiles | Appearance |
| --- | --- |
| [![Recording profiles and advanced options](video.png)](video.png) | [![Built-in themes and custom palette controls](appearance.png)](appearance.png) |

## Preview limits

- Test mixed-DPI recording, HDR, sound synchronization, Recycle Bin behavior, browser setup and remote destinations with non-sensitive data. Please [report problems](https://github.com/Bodring/ShareY/issues/new) with steps to reproduce, Windows version and display scaling. Leave out private screenshots, credentials and `Data`.
- Files of 4 GiB or more are excluded from gallery recycling. Keep backups of important files.
- In a synthetic 720p HEVC test the compact encoder averaged about 4% fewer frames per second than the previous full build. H.264 is a good starting point for fast motion. The compact FFmpeg omits AVS2, AVS3, JPEG XL, animated JPEG XL, SVG and ARIB subtitle decoders.

## Build from source

Use Windows x64 with PowerShell 7, Python 3.10 or newer, .NET SDK 10, .NET Framework 4.8 and LLVM-MinGW with `clang`, `clang++`, `windres` and `llvm-objdump` in PATH. Check out the source tag. The commands below use the pinned FFmpeg from the portable ZIP. Alternatively, build the [corresponding sources](https://github.com/Bodring/ShareY/releases/download/v1.0.0-windows-preview.4.7/ShareY-FFmpeg-9.1-source.zip) with the [encoder recipe](../../preview/encoder/README.md).

From the repository root, adjust the path to the extracted FFmpeg. The restore command downloads the pinned NuGet packages. An existing offline package folder can be used instead.

```powershell
git switch --detach v1.0.0-windows-preview.4.7
Set-Location preview
$encoder = 'C:/dev/ShareY Preview 1.0.0-4/engine/ffmpeg.exe'
$work = Join-Path $env:TEMP ("ShareY-" + [guid]::NewGuid().ToString('N'))
$packages = Join-Path $work packages
$build = Join-Path $work release
$dist = Join-Path $work distribution
python -B ./framework_worker.py --restore $packages
./build.ps1 -Release -Compact -Work $build -Packages $packages -EncoderFile $encoder
python -B ./package.py $build $dist
./verify-portable.ps1 -Path $dist -Work $build -HashesOnly
./test-hardening.ps1 -Folder "$dist/portable"
```

The published build includes the optional embedded GNF font. To include it, add `-Gnf C:/dev/fonts` to the build command with the [verified font](../../licenses/ShareY-examples.txt) in that folder. The standalone font is not part of the repository. Local builds may differ in timestamps, resource order and compiler version. Verify a local build against its own generated manifest.

[Developer guide](../../preview/README.md) · [Compact worker](../../preview/framework/README.md) · [GPL-3.0](../../LICENSE) · [Third-party notices](../../licenses/)
