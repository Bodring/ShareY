# Компактный движок для ShareY 1.0.0 под Windows x64

В ShareY 1.0.0 оболочка и отдельный процесс захвата `engine/LiteCapture.exe` используют системный .NET Framework 4.8 x64. Компактный вариант сохраняет все штатные режимы, включая HDR, PDF, создание собственных наборов значков и захват веб-страниц. В архив не включаются отдельный CoreCLR, SDK, компилятор и тестовые данные. Классическая сборка ShareY сохраняет свой процесс на .NET 11.

## Подготовка

Запускайте команды из `ShareY/preview` в PowerShell 7. Для разработки требуются Python 3.10+, .NET SDK 10 с Roslyn, LLVM-MinGW с clang, clang++ и windres, а также исходное дерево проекта с `ShareY/engine`, шрифтами и лицензиями. Путь к кодировщику указывает на результат [сборки FFmpeg](../encoder/README.md) или `engine/ffmpeg.exe` из [проверенного архива Update 7](https://github.com/Bodring/ShareY/releases/tag/v1.0.0-windows-preview.4.7).

[Список зависимостей](dependencies.json) хранит версии, пути и SHA-256 архивов и отдельных сборок. Упаковщик проверяет и [нативную библиотеку Skia](https://www.nuget.org/packages/SkiaSharp.NativeAssets.Win32/3.119.4), которая загружается при восстановлении пакетов. Её версию и контрольные суммы фиксирует [сценарий сборки](../framework_worker.py). Среди управляемых библиотек используются [SkiaSharp для net48](https://www.nuget.org/packages/SkiaSharp/3.119.4), [System.Text.Json](https://www.nuget.org/packages/System.Text.Json/10.0.15) и [System.Memory](https://www.nuget.org/packages/System.Memory/4.6.3). Дистрибутив содержит сведения о сторонних компонентах в `licenses`.

При наличии подходящего кеша NuGet или идентичных файлов в SDK сеть не нужна. Для воспроизводимой сборки на другой машине подготовьте отдельный каталог с одиннадцатью файлами .nupkg. Единственная команда загрузки в этом рецепте выполняется явно.

~~~powershell
$work = Join-Path $PWD '../../work/sharey-four/local-1.0.0'
$packages = Join-Path $work 'packages'
$encoder = 'C:/dev/sharey-ffmpeg6/build/ffmpeg.exe'
python -B ./framework_worker.py --restore $packages
~~~

Для автономной сборки перенесите этот каталог и файл кодировщика на рабочую машину. Сценарий проверяет хеши до распаковки. Если все библиотеки уже есть в локальном кеше, можно опустить `-Packages $packages`.

## Проверка и сборка

Используйте разные каталоги для тестов, релизной сборки и архива. При первом запуске выберите новую папку для каждой. `-Compact` выбирает среду выполнения. `-EncoderFile` независимо выбирает кодировщик. Маркеры `framework-worker` и `encoder.sha256` сохраняют выбор в ходе дальнейшей работы.

~~~powershell
$lab = Join-Path $work 'test'
$release = Join-Path $work 'release'
$distribution = Join-Path $work 'distribution'
./check-changes.ps1 -Work $lab -RebuildNative -Compact -Packages $packages -EncoderFile $encoder -Scope All,Languages,Frames
./check-changes.ps1 -Work $lab -SkipBuild -Compact -Scope Gallery,Video,Storage,Settings,System,Clipboard,Catalog,Navigation,Appearance
./test-services.ps1 -Work $lab
./test-dialogs.ps1 -Work $lab
./test-pdf.ps1 -Work $lab
./test-window.ps1 -Work $lab
./test-warm.ps1 -Work $lab
./build.ps1 -Work $release -Compact -Release -Packages $packages -EncoderFile $encoder
python -B ./package.py $release $distribution
./verify-portable.ps1 -Path $distribution -Work $release -HashesOnly
./test-hardening.ps1 -Folder "$distribution/portable"
~~~

После упаковки в `$distribution` появятся архив `ShareY-1.0.0-win-x64.zip`, файл `SHA256.txt` и распакованная копия `portable`. После распаковки запустите `ShareY.exe` из папки `ShareY 1.0.0`.

[Остальные испытания](../README.md) проверяют отрисовку, маску записи, видимость избранного при очистке, перенос настроек, очереди и языки. `test-dialogs.ps1` запускает примеры подтверждения в отдельном неактивном рабочем столе. Образцы PDF и браузеров не вызывают запись в пользовательский реестр. `test-services.ps1` использует временный словарь, локальные заглушки и контролируемую остановку синтетического получателя.

## Изменения кода

- [framework_worker.py](../framework_worker.py) адаптирует API в рабочем каталоге. Число замен задано для каждого участка. При расхождении с общими исходниками сборка останавливается.
- [FrameworkCompat.cs](FrameworkCompat.cs) обслуживает ограниченные чтения, аргументы процессов, системные пути и публикацию временного файла. [BinaryPipe.cs](../BinaryPipe.cs) защищает начало двоичного сообщения от появления преамбулы при перенаправлении ввода.
- Для обновления зависимости пересмотрите оба хеша, список уведомлений и совместимость с системными сборками. Повторите проверки изображений, очередей, потока браузера и запуска из распакованного комплекта.
- Python и PowerShell используются в процессе разработки. В работающей программе их нет. Для переносимой копии требуется Windows x64 с .NET Framework 4.8.
