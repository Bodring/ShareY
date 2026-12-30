# Разработка ShareY Preview 4 для Windows x64

[Выпуск Update 7](https://github.com/Bodring/ShareY/releases/tag/v1.0.0-windows-preview.4.7) · [Сборка из чистой копии](../docs/preview-4/README.md#build-from-source) · [Инструкция к программе](PREVIEW-RU.txt) · [Отдельный набор разработчика](../developer-kit/README.md)

## Как вносить изменения

| Задача | С чего начать | Как проверить |
|---|---|---|
| Поменять быстрые кнопки, порядок разделов, плотность в M1 | Внешний [Layout Studio](../developer-kit/README.md), `layouts/*.ini` | `check-layout` и `apply-layout` для закрытой чистой копии. Пересборка не требуется |
| Добавить самостоятельную функцию | `sharey-dev.py new my-tool ./my-tool` в каталоге набора. Измените `Tool.cs` и `module.ini` | Собрать ZIP командой `build`, проверить через `check`, подключить доверенный локальный пакет и найти команду в Ctrl+K |
| Уточнить расположение элементов | [Desktop.cs](Desktop.cs), [DesktopText.cs](DesktopText.cs), [Navigation.cs](Navigation.cs), файл нужной страницы | `./check-changes.ps1 -Scope Frames` |
| Добавить встроенную команду | Реестр [Features.cs](Features.cs), стабильный ID, надпись, значок, обработчик и условие доступности | Навигация, поиск и меню используют зарегистрированные действия. Список разрешённых ID раскладки согласуйте с комплектом разработки |
| Добавить страницу | [Pages.cs](Pages.cs), [Sections.cs](Sections.cs), [Interaction.cs](Interaction.cs), [CommandSearch.cs](CommandSearch.cs). Новый файл внесите в `$sources` в [build.ps1](build.ps1) | Включите маршрут в [TestLocales.cs](TestLocales.cs), добавьте проверку клавиатуры и снимок в [TestFrames.cs](TestFrames.cs) |
| Добавить команду ядра | Сверить номера в [Program.cs](Program.cs), [PreviewDecl.h](PreviewDecl.h), [PreviewCore.h](PreviewCore.h). Добавить проверку параметров на границе процесса | `./check-changes.ps1 -RebuildNative -Scope All` и профильная проверка движка |

Редактор, сборщик, шаблоны и снимки размещаются отдельно. В чистой программе нет служебной панели, тестовых команд, сканирования каталога расширений или процесса редактора. Для обычной работы не нужен Python. Ограничения комплекта, порядок подключения, откат и локальная сборка описаны в [руководстве](../developer-kit/README.md).

## Короткий цикл для интерфейса

Запускайте команды из `ShareY/preview` в PowerShell 7. Для первого запуска подготовьте `$packages` и `$encoder` по [инструкции](framework/README.md). Для сборки нужны файлы проекта в `engine`, Clang, Clang++, windres из LLVM-MinGW, .NET SDK 10 с Roslyn, .NET Framework 4.8 и Python 3.10+. При необходимости передайте `-Python` с полным путём. Для необязательного шрифта GNF есть параметр `-Gnf` в `build.ps1`.

~~~powershell
./check-changes.ps1 -Scope Navigation,Appearance -RebuildNative -Compact -Packages $packages -EncoderFile $encoder
./check-changes.ps1 -Scope Frames -Layout M1 -SkipBuild
./check-changes.ps1 -Scope Catalog,Gallery,Clipboard
./check-changes.ps1 -Scope All,Frames -RebuildNative
./check-changes.ps1 -Scope Navigation,Gallery,Video,Storage,Settings,System,Appearance,Catalog,Clipboard -SkipBuild
~~~

Для сравнения производительности соберите обе версии с одинаковыми ключами в отдельных каталогах. После изменения формата QR пересоберите вместе оболочку, ядро и GalleryWorker через `-RebuildNative`. Новый обработчик принимает также прежний BGRA. Для старого обработчика нужна прежняя оболочка.

~~~powershell
& $Python ./measure-stages.py $Work $NewResults --files 1250 --rounds 3 --settle 2.5
& $Python ./measure-stages.py $Work $TrayResults --files 1250 --rounds 1 --settle 1 --idle 60 --cycles 10
./test-tray.ps1 -Work $Work
./measure-qr.ps1 -Work $Work
& $Python ./test-pixel-pipes.py "$Work/run"
~~~

Для сравнения быстрых открытий используйте одинаковые параметры `--settle 0.45 --idle 2 --cycles 20` на обеих сборках. Вычтите значения `cpu_ms` и `cpu_cycles` в строке `idle-2` из соответствующих значений в `final`. Второй счётчик показывает процессорные циклы. Не переводите их в секунды по паспортной частоте процессора.

Для длинной серии выполните первую команду по одному разу на сборку и на каждый повтор с новым каталогом результатов. Затем передайте каталоги двух версий второй команде.

~~~powershell
& $Python ./measure-stages.py $Work $Results --files 1250 --rounds 1 --settle 0.45 --idle 2 --cycles 100
& $Python ./compare-gallery.py --before $BaseA $BaseB --after $NewA $NewB --output $Csv
~~~

Первый вход строит индекс. Следующие 100 открытий проверяют неизменную галерею. В строках `close-reopen` снимок счётчиков сделан через 250 мс после скрытия окна, до отложенной очистки. Для оценки накопления памяти сравнивайте `idle-2` и `final` с одинаковой паузой в 2 с. Сводка проверяет порядок действий и число процессов, отдельно показывает процессорное время и циклы по четвертям серии. Для двух запусков медиана равна полусумме.

Для замеров в трее задайте отдельный новый каталог результатов. Режим `--idle 60` отключает снимки окон и снимает показания через 2, 10 и 60 секунд от команды закрытия галереи. После `--cycles 10` повторных открытий последняя точка берётся через 2 секунды. Поле `sample_ms` отсчитывается от команды, `delta_cpu_ms` показывает разницу накопленного времени CPU между соседними точками. При смене состава процессов разница не учитывает уже завершившиеся процессы. Тест `test-tray.ps1` проверяет таймер и пиксели резервных значков без запуска оболочки.

Первый сценарий использует сборку `-Test`, Python с Pillow и отдельную копию с синтетическими файлами на каждый запуск. Нужен рабочий стол с доступным треем. Для измерения чистой поставки укажите каталог результата `package.py` вместо `$Work` и добавьте `--release`. В `samples.csv` время измеряется до ответа видимого окна или его скрытия. Загрузка миниатюр может продолжаться. Через заданную паузу сценарий суммирует частную резидентную память, выделенную частную память и накопленное время CPU живых процессов дерева. Счётчики дескрипторов относятся к оболочке. Сценарий QR работает с искусственным PNG в памяти без системного буфера обмена. Он раздельно измеряет подготовку данных в пустой поток и полное распознавание с запуском обработчика.

[check-changes.ps1](check-changes.ps1) работает в `work/sharey-four/test`. При первом запуске он собирает тестовую копию и создаёт набор из 1 250 файлов в её пустом каталоге QA. При правках на C# он собирает только оболочку. После изменений в C, C++, заголовках, правилах `stage.py` и генераторах движка укажите `-RebuildNative`. Ключ `-SkipBuild` запускает уже собранную тестовую версию.

Команда печатает путь к новому каталогу `check-…`. В нём остаются журналы и новые снимки именно этого запуска. Каждый проверочный процесс имеет свой сценарий. Параметры `SHAREY_QA_*` вызывающего процесса восстанавливаются. Для повторной проверки дождитесь завершения текущего теста.

| Выбор `-Scope` | Содержание |
|---|---|
| Navigation, Settings, System, Appearance | Клавиатура, поиск, параметры, диагностика, перенос INI, оформление, размер и положение окна |
| Catalog, Gallery, Clipboard | Индекс и файлы, выделение и просмотр, обработка изображения в памяти |
| Video, Storage | Запись, профили, локальная доставка и заглушки внешних служб |
| Modules | Пример в отдельной тестовой папке, раскладка, вызов и завершение. Медиадвижок для этого сценария не копируется |
| Languages | Шесть языков и границы элементов управления на четырёх ширинах, в том числе в списке галереи |
| Desktop | Геометрия боковой панели, смена активности, чёткость шрифтов и центр текста на поверхностях GDI. Смещения в журнале измерены в физических пикселях |
| Frames | По 18 снимков M1 для каждого дисплея. Откройте `Frames.md` в папке проверки |
| All | Общий прогон, окно, модуль и языки. Для галереи эталонов укажите `All,Frames` |

В Update 7 поддерживается только M1. При чтении сохранённых конфигураций пункты «Видео и GIF», «Профили» и «Расширение» открываются как вложенные настройки. Пункты «О программе» и «Справка» объединены. Для выбора дисплеев есть `-Display Narrowest` и `-Display Widest`. Они обозначают фактическую ширину экрана, DPI берётся из окна. На одном дисплее достаточно выбрать один вариант. Папка отчёта предназначена для внутренней работы, отдельные экраны могут содержать путь к тестовому каталогу.

### Проверка Update 7 в отдельном каталоге

Для сборки Update 7 используйте [компактный рабочий процесс на .NET Framework 4.8](framework/README.md) и [рецепт FFmpeg 9.1](encoder/README.md) или проверенный файл `engine/ffmpeg.exe` из отдельной распакованной копии Update 7. В примерах ниже замените путь к нему на свой. Параметр `-EncoderFile` передаётся при полной сборке движка. В этом же рабочем каталоге следующие инкрементальные сборки сохраняют выбранный вариант. В новой папке без этого параметра будет использован исходный кодировщик Classic.

Подготовьте локальные пакеты по [инструкции](framework/README.md) или уберите `-Packages $packages`, если их содержимое уже есть в кеше NuGet. Перед выпуском соберите движок в новой папке. Это исключает влияние старых DLL. Параметр `-Work` указывает на каталог сборки с вложенной папкой `run`. Для `test-hardening.ps1` укажите саму папку с исполняемыми файлами. Все команды ниже используют тестовый профиль и создают собственные примеры.

~~~powershell
$lab = Join-Path $PWD "../../work/sharey-four/local-u7/test"
$packages = Join-Path $PWD "../../work/sharey-four/local-u7/packages"
$encoder = "C:/dev/sharey-ffmpeg6/build/ffmpeg.exe"
./check-changes.ps1 -Work $lab -RebuildNative -Compact -Packages $packages -EncoderFile $encoder -Scope All,Frames,Languages
./check-changes.ps1 -Work $lab -SkipBuild -Compact -Scope Navigation,Gallery,Video,Storage,Settings,System,Appearance,Catalog,Clipboard
./test-prefs.ps1 -Work $lab
./test-retention.ps1 -Work $lab
./test-media.ps1 -Work $lab
./test-quality.ps1 -Work $lab
python -B ../src/tests/image_export.py "$lab/run/engine/ImageExport.dll"
node ../src/tests/render-contract.cjs
./test-backdrop.ps1 -Work $lab -Sanitize
./test-catalog.ps1 -Work $lab -Sanitize
./test-shade.ps1 -Work $lab -ResourcesOnly
./test-window.ps1 -Work $lab
./test-dialogs.ps1 -Work $lab
./test-pdf.ps1 -Work $lab
./test-hardening.ps1 -Folder "$lab/run"
~~~

Для `-Sanitize` нужен Clang с библиотеками AddressSanitizer и UndefinedBehaviorSanitizer. Режим относится к двум отдельным проверочным программам на C. Комплект выпуска собирается без этих библиотек. При проверке буфера используются искусственные последовательности и собственные байты PNG. Реальные вставки во внешние приложения и запись с физических звуковых устройств требуют отдельной проверки.

### Сравнить изменения с эталоном

Сначала подготовьте эталонный прогон с `-Scope Frames` и сохраните каталог `check-*`, в котором создан `Frames.md`. Проверку можно запустить из исходников или отдельно по двум готовым сериям. Укажите в `$ref` свой эталон, если масштабы Windows и шрифты отличаются. Все пути должны быть на одном локальном диске.

~~~powershell
$ref = "C:/dev/sharey-checks/reference"
./check-changes.ps1 -Scope Frames -Layout M1 -ReferenceFrames $ref
./test-frame-review.ps1 -Reference $ref
~~~

Сравнивайте одинаковые режимы и семейства на обоих прогонах. Для `Frames` и `Languages` ключ `-FrameMode Light` или `-FrameMode Dark` временно задаёт режим тестового профиля. Без ключа действует текущий режим. Для `Frames` можно выбрать встроенную тему через `-FrameFamily` либо уже сохранённую в тестовой папке `Data/Themes` через `-FramePalette` с именем без расширения. Эти ключи взаимоисключающие. Укажите имя на плитке. Тест восстанавливает исходную палитру после съёмки. Перед сравнением проверьте строки `Visual check` и `Screen` в журналах.

~~~powershell
./check-changes.ps1 -Work $lab -SkipBuild -Scope Frames,Languages -FrameMode Light
./check-changes.ps1 -Work $lab -SkipBuild -Scope Frames -FrameMode Light -FrameFamily Nord
./check-changes.ps1 -Work $lab -SkipBuild -Scope Frames -FrameMode Dark -FrameFamily Nord
~~~

После правок в [общей таблице цветов](../src/palette.h) пересоберите движок и оболочку вместе через `-RebuildNative`. В каждой строке сначала хранятся три значения COLORREF для тёмного режима, затем три для светлого. Порядок цветов внутри тройки — фон, текст, акцент. Порядковые номера палитр используются в старых настройках и сохранённых темах. Внешний вид окон проверяют `Appearance` и `Desktop`, выбор формата записи — `Video`, вспомогательные окна движка — [test-dialogs.ps1](test-dialogs.ps1).

[compare-frames.ps1](compare-frames.ps1) сравнивает каналы RGBA и создаёт `comparison/Changes.md`, таблицу `Pixels.csv` и карты отличий. Укажите `-FailOnFrameChange` для остановки после записи отчёта, если хотя бы один пиксель отличается. `-FrameTolerance` задаёт допустимую разницу для каждого канала от 0 до 254. Порог по умолчанию равен нулю. Скрипт не изменяет эталон. В PowerShell 7 используется встроенная System.Drawing, библиотека для сравнения в ShareY не добавляется.

## Устройство программы

- В [Program.cs](Program.cs) предусмотрены отдельные команды редактора, проекта, PDF и мастера расширения. При `--tray` работает поток Win32. До первого запроса окна главный поток ждёт событие. Очередь проверяется под блокировкой при активации и выходе. Код 3 зарезервирован. Мьютексы, каталог, классы окон и версии старых выпусков сохранены раздельно.
- [stage.py](stage.py) готовит копию движка без запуска прежнего окна. [bundle.py](bundle.py) создаёт `PreviewMovie.cs` и ресурс `ShareY.Desktop` с палитрой, строками и небольшими значками. Списки файлов основной и тестовой сборок заданы в [build.ps1](build.ps1). Для сверки со старой веб-оболочкой используйте [архив исходников Update 7](https://github.com/Bodring/ShareY/tree/v1.0.0-windows-preview.4.7/preview). Оболочка не использует WebView2, HTML или локальный веб-сервер. Каталог Browser относится к отдельному расширению браузера.
- [Shell.cs](Shell.cs) и [Bridge.cs](Bridge.cs) передают события напрямую. [Targets.cs](Targets.cs) сверяет PID и геометрию цели, затем Win32 проверяет цель повторно. При скрытии окна освобождаются поверхности, миниатюры и наблюдатели. У большой библиотеки остаются идентификаторы выделения и положение прокрутки. После короткой паузы в трее допускается сборка управляемой памяти, если выгружен каталог более чем из 4 096 элементов. Быстрый возврат отменяет её.
- [CatalogScan.cs](CatalogScan.cs) на странице захвата отбирает недавние файлы, журнал и последнюю запись. Галерея и поиск запрашивают полный каталог. [Catalog.cs](Catalog.cs) хранит индекс метаданных без пикселей. Перед повторным использованием полных таблиц сверяются пути, размеры и метки времени. Неполный результат не заменяет индекс. События наблюдателя, отмена, недоступный каталог и несовпадение записей обработаны отдельно. Действия с файлами проверяют идентичность через открытый дескриптор.
- [Thumbnails.cs](Thumbnails.cs), [NativeImage.cs](NativeImage.cs), [PreviewImage.c](PreviewImage.c) и [ViewerFrame.cs](ViewerFrame.cs) ограничивают очередь, объём миниатюр и декодируемую область. [GalleryLayout.cs](GalleryLayout.cs) отделяет расчёт сетки и координат от отрисовки. [GalleryProfile.cs](GalleryProfile.cs) откладывает чтение состава больших подборок до обращения к ним.
- [DesktopAccessibility.cs](DesktopAccessibility.cs) переиспользует объект доступности живого элемента. Для `OBJID_CLIENT` предусмотрен ответ на [WM_GETOBJECT](https://learn.microsoft.com/en-us/windows/win32/winauto/wm-getobject) через [LresultFromObject](https://learn.microsoft.com/en-us/windows/win32/api/oleacc/nf-oleacc-lresultfromobject). Нативное поле ввода использует собственный провайдер. Проверяйте дерево через `qa-access.ps1 -Mode Tree`. У управляемого клиента PowerShell в этой конфигурации виден только дочерний HWND поля, полный обход проверяется также нативным клиентом.
- Файл [LayoutSpec.cs](LayoutSpec.cs) используется оболочкой и отдельным редактором. Допускаются схемы раскладки 1 и 2. У модуля версия API 1. Программа читает один `Modules/active.ini` размером до 64 КиБ. Перед запуском по команде проверяет путь и SHA-256, запускает отдельный процесс и снимает ссылку при выходе. Хеш проверяет целостность локальной копии. Модуль получает обычные права пользователя. Подключайте только собственные или проверенные сборки. Онлайн-каталога, загрузчика и изоляции кода в этом выпуске нет.

## Полная сборка и проверка

~~~powershell
$py = "python"
$work = "../../work/sharey-four/local-u7"
$lab = "$work/test"
$packages = "$work/packages"
$encoder = "C:/dev/sharey-ffmpeg6/build/ffmpeg.exe"
./build.ps1 -Work $lab -Test -Compact -Packages $packages -EncoderFile $encoder
./check-changes.ps1 -Work $lab -Scope All -SkipBuild -Compact
./qa-icons.ps1 -Work $lab
./qa-access.ps1 -Work $lab -Mode Tree -Groups 1
./qa-access.ps1 -Work $lab -Mode Lookup -Groups 8
./qa-access.ps1 -Work $lab -Mode Click -Groups 8
./test-compat.ps1 -Work $lab
./test-gestures.ps1 -Work $lab
./test-capture.ps1 -Work $lab
./test-warm.ps1 -Work $lab
./test-dialogs.ps1 -Work $lab
./test-shade.ps1 -Work $lab
./test-picker.ps1 -Work $lab
./test-scroll.ps1 -Work $lab
./test-pdf.ps1 -Work $lab
./test-viewer.ps1 -Work $lab
./test-media.ps1 -Work $lab
./test-quality.ps1 -Work $lab
./test-services.ps1 -Work $lab
./test-platform.ps1 -Work $lab
./test-worker-fonts.ps1 -Work $lab
./test-retention.ps1 -Work $lab
./test-screen.ps1 -Work $lab
./test-window.ps1 -Work $lab
./build.ps1 -Work "$work/release" -Release -Compact -Packages $packages -EncoderFile $encoder
./test-hardening.ps1 -Folder "$work/release/run"
& $py -B -I ./test-pixel-pipes.py "$work/release/run"
~~~

При сборке с `-Engine` Preview компилирует `engine/PreviewPdf.dll` из [PreviewPdf.cpp](PreviewPdf.cpp). Для каждого PDF запускается отдельный процесс `LiteCapture`. Он держит исходный файл открытым до завершения работы, а выбранный фрагмент заново отрисовывает из документа через системный `Windows.Data.Pdf`. [Сценарий сборки PDF](pdf_capture.py) меняет только рабочую копию исходников. В компактной поставке используются SkiaSharp для net48 и нативная `libSkiaSharp.dll`. Путь к PDF через системный WinRT открыт только в `PreviewPdf.dll`. Библиотека `WinRT.Runtime.dll` в компактной сборке не нужна. Classic собирается отдельно.

`./test-dialogs.ps1 -Work $lab` проверяет выбор страницы PDF, объединение областей, прокрутку и подтверждения подключения к браузерам на изолированном рабочем столе. `./test-pdf.ps1` проверяет загрузку модуля по требованию, сохранение векторных деталей, границы страниц и блокировку подмены файла на созданном для теста PDF. `./test-window.ps1` проверяет геометрию окон, курсор, цвет и отказы на искусственном изображении в памяти. Обе команды используют отдельные рабочие каталоги.

Для проверки маски записи `./test-shade.ps1` создаёт временный рабочий стол Windows и оставляет его неактивным. Если среда запрещает создание рабочего стола, `./test-shade.ps1 -ResourcesOnly` проверяет геометрию, память, дескрипторы и остановку искусственного аудиопотока. В этом режиме проверка отрисовки пропускается. Результаты сохраняются отдельно в `qa/native-shade.log` и `qa/native-shade-resources.log`.

В `$py` можно задать полный путь к Python. Тестовый и рабочий варианты собираются раздельно в `test/run` и `release/run`. Ключ `-Test` включает команды `--smoke`, `--session-test`, `--ocr-test`, тестовый рендеринг и подмены ввода. Сборка без `-Test` исключает эти точки входа из оболочки, движка и фоновых процессов. Упаковщик проверяет готовые файлы, в том числе наличие команд импорта значков, обработки видео и подключения расширений. Набор изображений для него создаёт [seed-fixtures.py](seed-fixtures.py). Пробы нативного движка выполняются на искусственных пикселях и тестовом буфере. При проверке системных каналов, рабочих столов, микрофона, браузерных профилей и облачных учётных записей ведите отдельный протокол.

Для длинных серий используйте только один параметр теста за раз. Уберите ранее заданные `SHAREY_QA_*` в отдельной сессии PowerShell. Галерея, дочерние окна и тестовый пример пишут сведения о ресурсах в `qa/steps.txt` соответствующей копии. Название одно и то же, поэтому сохраняйте лог каждого запуска.

~~~powershell
$env:SHAREY_QA_VIEWS = "200"
try { ./qa.ps1 -Work $lab } finally { Remove-Item Env:SHAREY_QA_VIEWS }
$env:SHAREY_QA_CYCLES = "500"
try { ./qa.ps1 -Work $lab } finally { Remove-Item Env:SHAREY_QA_CYCLES }
$env:SHAREY_QA_VIEWER_STRESS = "1"
try { ./qa.ps1 -Work $lab } finally { Remove-Item Env:SHAREY_QA_VIEWER_STRESS }
# Укажите 1000 для длительной серии с дополнительными паузами 30 и 60 с
$env:SHAREY_QA_TOOL_CYCLES = "300"
try { ./qa-modules.ps1 -Work $lab } finally { Remove-Item Env:SHAREY_QA_TOOL_CYCLES }
~~~

[Проверка передачи изображений](test-pixel-pipes.py) запускает штатный `GalleryWorker.exe` из указанной локальной сборки. Она проверяет QR-коды на высоких и широких кадрах, получение заголовка по частям, PNG, JPEG, автоматический выбор формата и отказ на повреждённых данных. Использует только тестовые пиксели в памяти. Запускайте её для собственных доверенных сборок до создания профиля.

### Два самостоятельных архива

Используйте свободные каталоги. После локальной `-Shell` для выпуска выполните `./build.ps1 -Release -Core -Shell` при актуальном движке либо полную `./build.ps1 -Release`. Упаковщик проверяет тип сборки, хеш движка, состав и запрещённые входы. Он отказывается заменять существующие ZIP и portable.

~~~powershell
$dest = "$work/build-" + [guid]::NewGuid().ToString("N")
& $py ./package.py "$work/release" $dest
& $py -B -I ./test-pixel-pipes.py "$dest/portable"
./verify-portable.ps1 -Path $dest -Work "$work/release" -ColdTray

$kit = "$work/kit-" + [guid]::NewGuid().ToString("N")
../developer-kit/build-studio.ps1 -OutDir "$kit/build"
& $py ./pack-kit.py $kit
& $py ../developer-kit/sharey-dev.py build ../developer-kit/example "$kit/text-stats.zip"
& $py ../developer-kit/verify-kit.py "$dest/portable"
~~~

`verify-portable.ps1` распаковывает ZIP в отдельную рабочую папку, сверяет хеши и проверяет профиль, активацию и выход. `-ColdTray` проверяет завершение до первого открытия и отсутствие скрытых окон WinForms. Для одной сверки состава укажите `-HashesOnly`. Вариант для разработки упаковывает [pack-kit.py](pack-kit.py). Там есть общий контракт, шаблон и редактор. Пример остаётся отдельным ZIP.

### Память

Закройте запущенные вручную экземпляры Preview 4 перед проверкой рабочей версии. Замер прервётся, если найдёт её мьютекс или окно трея. Тестовая сборка имеет другой мьютекс. Для большой библиотеки один раз запустите `& $py ./seed-large.py`. Получится отдельный набор из 12 500 PNG. Для воспроизводимых результатов не меняйте файлы в обеих тестовых библиотеках до конца замеров.

~~~powershell
& $py ./measure-native.py 4 3 --from $dest --long
& $py ./measure-native.py 4 3 --from $dest --appearance --capture-only
& $py ./measure-native.py 4 3 --from $dest --views
& $py ./measure-native.py 4 3 --from $dest --large
& $py ./measure-native.py 4 3 --from $dest --cycles --library-only
& $py ./measure-native.py 4 1 --from $dest --stress-views
& $py ./measure-native.py 4 1 --from $dest --stress-views --viewer-count 1000
& $py ./measure-native.py 4 1 --from $dest --large --tray-cycles
& $py ./measure-native.py 4 3 --from $dest --example --capture-only --sample "$kit/text-stats.zip"
& $py ./measure-native.py 4 3 --from $dest --exercise --sample "$kit/text-stats.zip"
& $py ./measure-native.py 4 3 --from $dest --exercise --many-tools --sample "$kit/text-stats.zip"
~~~

Работайте на локальных доверенных ZIP. В `--from` разрешены каталоги выпуска и работы проекта, в `--sample` — собранный в рабочем каталоге пример. Без `--from` выбирается исходная папка соответствующего Preview. Каждый повтор требует места для полной распаковки. Скрипт выводит путь к `memory.csv` и в конце — `DONE` с SHA-256 архива. В таблице остаются все процессы группы, частная резидентная память и Private Bytes в МиБ. Процесс проверки в группу не входит. Рабочий набор Windows принудительно не сокращается.

`--long` включает замер через минуту в трее. `--stress-views` последовательно открывает и закрывает просмотр 200 раз. При добавлении параметра `--viewer-count 1000` сценарий проверяет 1 000 открытий, счётчики дескрипторов, GDI и USER, затем возврат через трей. Разрешено от 25 до 2 500 повторов с шагом 25. `--tray-cycles` выполняет десять возвратов в галерею. `--example` подключает модуль без запуска, `--exercise` запускает его по кнопке и снимает показания до открытия, вместе с дочерним процессом и после закрытия. Опция `--many-tools` создаёт 64 записи для одного и того же примера с разными ID в закрытой копии для замеров. Проверяются хеши, отказ при добавлении 65-й записи и запуск одной команды из конца списка. Остальные копии не запускаются.

Повторное вычисление медиан по готовым сериям не запускает приложение. Укажите свободное имя выходного файла. Для новых замеров вместо трёх файлов из Update 1 подставьте соответствующие `memory.csv`.

~~~powershell
$base = "../../outputs/ShareY/Preview-1.0.0-4"
$c = "$base/checks"
$u = "$base/Update-1/checks"
& $py ./report-memory.py "$c/processes-3.csv" "$c/processes-4.csv" --appearance "$c/look-3.csv" "$c/look-4.csv" --views "$c/views-3.csv" "$c/views-4.csv" --update "$u/ram-long.csv" "$u/ram-look.csv" "$u/ram-views.csv" --output "$work/compare-update.csv"
~~~


### Сравнить два изменения в Preview 4

[compare-memory.py](compare-memory.py) читает две серии одного сценария, включая `--exercise`, `--large` и `--stress-views`. Файлы `memory.csv` должны иметь одинаковые состояния, число повторов, окно и паузы. Итоговый CSV показывает обе медианы, изменение в МиБ, крайние замеры, число процессов и дополнительные счётчики Windows при наличии. Скрипт не запускает программу и не меняет профиль.

~~~powershell
& $py ./test-memory-report.py
& $py ./compare-memory.py "$u/ram-active.csv" "$u/ram-many.csv" --output "$work/one-versus-many.csv"
~~~

В примере `$u` — папка проверок Update 1 из предыдущего блока. Замените два входных пути, чтобы проверить собственные сборки. Не смешивайте разные сценарии. Сохраняйте журнал с SHA-256 каждой сборки рядом с исходными данными. Если нужна автоматическая проверка, передайте числовой порог через `--max-growth` в МиБ, например `--max-growth 1.50`. Без параметра числового порога нет. Код возврата 0 означает успешное формирование отчёта в пределах заданных условий, 2 — несовместимые данные или ошибку ввода, 3 — превышение порога хотя бы в одном состоянии. В случае превышения отчёт сохраняется.

### Сравнение отрисовки области и редактора

Для двух независимых сборок `build.ps1 -Test` запустите из preview в PowerShell с LLVM-MinGW в PATH. Для результата используйте отдельную папку.

~~~powershell
./measure-viewport.ps1 -Before $oldWork -After $newWork -OutDir $results
~~~

Стенд собирается с исходниками из run/src каждой сборки. Он выводит искусственный кадр в DIB без чтения рабочего стола. В viewport.csv режим 0 означает затемнение без фигурного выреза, 1 — фон проекта при 100%, 4 — овал в режиме захвата. Режимы 2, 3, 5, 6 и 7 проверяют смещение, увеличение, многоугольник, прямоугольник и перерисовку части кадра. После одного прогрева записываются средние время, время CPU и миллионы циклов на проход за n повторов. Для коротких проходов точнее сравнивать циклы. Пики рабочего набора и выделенной памяти включают буферы стенда. Несовпадение SHA-256 выходных пикселей или рост числа объектов GDI прерывает тест. Время получения кадра, панели и работа с файлами в замер не входят.

### Оформление выделения области

В Windows общие параметры отрисовки находятся в `src/CaptureStyle.h`. Preview использует уже загруженный профиль M1 из InterfaceNative.h. В цикле рисования настройки с диска не читаются. Для изменения визуальных параметров используйте существующую схему InterfaceSpec.txt и InterfaceDefault.txt. Систему координат исходного кадра и экспортный масштаб это не меняет.

- Настройка ToolbarLinked выбирает SCALE или TOOLBAR, затем применяется DPI монитора. LaunchBar ограничивает размер, если не хватает места. Нижняя панель, лупа и подпись на том же мониторе используют масштаб панели с учётом ограничения. Другой монитор учитывает свой DPI.
- Размеры значков обеих полос задаёт icon. Шаг зависит от step и density относительно начального профиля и ограничен 32–52 единицами в обычном режиме. Compact уменьшает шаг пропорционально. Значки ограничены свободным местом в кнопках.
- Подписи, элементы действий и меню используют caption, action и popup с соответствующими весами. Заголовки остаются на label. Для сохранения явного выбора пользователя радиус из настроек панели имеет приоритет над общим радиусом M1.
- Для проверки используйте `test-gestures.ps1` на сборке -Test. В captureStyles проверяются 216 комбинаций, в том числе смена монитора и неизменность рамки и экспорта.
