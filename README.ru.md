<p align="center">
  <img src="src/ShareY.svg" alt="" width="88" height="88">
</p>
<h1 align="center">ShareY</h1>
<p align="center">Снимки экрана, разметка, распознавание текста и запись видео для Windows и macOS</p>
<p align="center"><a href="README.md" lang="en">English</a> · <strong>Русский</strong></p>

Я сделал ShareY, потому что мне часто хватает одного фрагмента экрана и стрелки. Выделяю нужное место, добавляю пару слов и вставляю снимок в чат. Если на одном кадре сложно показать, куда нажимать и что произойдёт дальше, записываю GIF или MP4.

## Скачать ShareY

| Версия | Windows x64 | macOS 15 и новее |
| --- | --- | --- |
| [**0.5.16 · Стабильная**](https://github.com/Bodring/ShareY/releases/tag/v0.5.16-preview) | [Установщик](https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Setup-x64.exe) · [Portable](https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Portable-x64.7z) | Только Windows |
| [**0.8.1 · Пре-релиз**](https://github.com/Bodring/ShareY/releases/tag/v0.8.1-preview) | [Установщик](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-Setup-x64.exe) · [Portable](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-Portable-x64.7z) | [Apple Silicon · ZIP](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-macOS-arm64.zip) |

Я пока тестирую версию для Mac. У приложения локальная подпись ad hoc. Оно ещё не прошло нотариальное заверение Apple, поэтому macOS может заблокировать первый запуск.

## ShareY на Windows и macOS

| Windows · Галерея | macOS · Захват |
| --- | --- |
| [![Галерея Windows с выбранным снимком озера Морейн](docs/demo/gallery.png)](docs/demo/gallery.png) | [![Выбор области, окна или монитора на Mac и примеры имён файлов](docs/demo/macos/capture.png)](docs/demo/macos/capture.png) |

<details>
<summary><strong>Сравнить панель разметки и запись экрана на обеих системах</strong></summary>

| Windows | macOS |
| --- | --- |
| [![Порядок инструментов на панели Windows](docs/demo/toolbar.png)](docs/demo/toolbar.png) | [![Настройка панели редактора на Mac в светлой теме](docs/demo/macos/toolbar.png)](docs/demo/macos/toolbar.png) |
| [![Параметры записи MP4 и GIF в Windows](docs/demo/recording.png)](docs/demo/recording.png) | [![Запуск записи MP4 или GIF на Mac](docs/demo/macos/recording.png)](docs/demo/macos/recording.png) |

</details>

## Горячие клавиши

| Действие | Windows | macOS |
| --- | --- | --- |
| Выделить область | Ctrl + Print Screen | Control + Shift + 1 |
| Снять активное окно | Alt + Print Screen | Control + Shift + 2 |
| Снять монитор | Print Screen | Control + Shift + 3 |
| Записать MP4 | Shift + Print Screen | Control + Shift + 4 |
| Скопировать текст с последнего сохранённого снимка¹ | Ctrl + Shift + 5 | Control + Shift + 5 |
| Записать GIF | Ctrl + Shift + Print Screen | Control + Shift + 6 |
| Взять цвет пикселя | Ctrl + I | Control + Shift + 7 |
| Повторить снимок области¹ | Ctrl + Shift + 8 | Control + Shift + 8 |

¹ Эти две команды доступны в 0.8.1.

Для MP4 в этой версии можно отдельно включить микрофон и системный звук. По умолчанию оба выключены.

## Как я переношу работу между компьютерами

В 0.8.1 я могу сохранить [проект со слоями](https://github.com/Bodring/ShareY/blob/codex/platform-sync/docs/projects.md) через **Ctrl + S** в Windows или **⌘S** на Mac и продолжить на другом компьютере.

**В файле `.sharey` остаётся весь исходный снимок**, включая участки за рамкой и под размытием. Перед отправкой я экспортирую PNG и проверяю, что на нём видно.

Чтобы перенести 37 [общих настроек](https://github.com/Bodring/ShareY/blob/codex/platform-sync/docs/settings-ini.md), в разделе **«Общие»** экспортируйте `ShareY-Settings.ini`, затем импортируйте файл на другом компьютере. Папки, назначения клавиш, история и учётные данные останутся на своём месте.

[Что ещё появилось в 0.8.1](https://github.com/Bodring/ShareY/tree/codex/platform-sync#readme) · [Возможности обеих платформ](https://github.com/Bodring/ShareY/blob/codex/platform-sync/docs/feature-matrix.md)

## ShareY и ShareX в трее

Я сравнил ShareY 0.5.16 и ShareX 22.5.0 на одном ПК с Windows 11. В этом тесте ShareY занимала **на 92,8% меньше ОЗУ в покое**. Полный рабочий набор составил 14,74 МиБ против 204,19 МиБ у ShareX. При запуске в трей ShareY дошла до первого ожидания ввода за **37,0 мс**, ShareX — за 214,7 мс.

[![В покое у ShareY и ShareX соответственно 14,74 и 204,19 МиБ ОЗУ, из них 1,83 и 80,10 МиБ принадлежат только процессу. Время до первого ожидания ввода составляет 37,0 и 214,7 мс.](docs/performance/tray.png)](docs/performance/README.md)

На графике показаны медианы шести запусков. Пиковый расход ОЗУ и скорость создания снимка в этот тест не входили. [Условия теста, исходные данные и скрипты](docs/performance/README.md)

## Шесть вариантов оформления

В ShareY можно сочетать палитры, шрифты, значки и форму кнопок. Сравните компактную панель Gruvbox с пиксельными значками и Rosé Pine Dawn с тонкими линиями и круглыми кнопками. Нажмите на любой пример, чтобы увидеть всё окно.

| Тёмные темы | Светлые темы |
| --- | --- |
| **Gruvbox** · Ubuntu Mono · Retro 16<br>[![Предпросмотр ShareY в теме Gruvbox со значками «Retro 16»](docs/appearance/gruvbox.png)](docs/appearance/gruvbox-window.png) | **Rosé Pine Dawn** · Inter · Линейные<br>[![Предпросмотр ShareY в теме Rosé Pine Dawn со значками «Линейные»](docs/appearance/rose-pine-dawn.png)](docs/appearance/rose-pine-dawn-window.png) |
| **Catppuccin** · Inter · Классические<br>[![Предпросмотр ShareY в теме Catppuccin со значками «Классические»](docs/appearance/catppuccin.png)](docs/appearance/catppuccin-window.png) | **Solarized** · Inter · Pixelarticons<br>[![Предпросмотр ShareY в теме Solarized со значками «Pixelarticons»](docs/appearance/solarized.png)](docs/appearance/solarized-window.png) |
| **Prism** · IBM Plex Sans · Оптика<br>[![Предпросмотр ShareY в теме Prism со значками «Оптика»](docs/appearance/prism.png)](docs/appearance/prism-window.png) | **Everforest** · IBM Plex Sans · HackerNoon<br>[![Предпросмотр ShareY в теме Everforest со значками «HackerNoon»](docs/appearance/everforest.png)](docs/appearance/everforest-window.png) |

[Скачать шесть тем в ZIP](https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Themes.zip) · [Окна настроек, панели редактора и параметры каждой темы](docs/appearance/README.md)

Распакуйте архив. В разделе **«Внешний вид»** сохраните своё оформление через **«Экспорт темы»**, затем нажмите **«Импорт темы»** и откройте выбранный файл `.ini`. Набор значков из подписи к снимку выберите отдельно в разделе **«Значки и боковая панель»**.

## Как отметить место на снимке

Вот как я бы показал место встречи у озера. На Mac нажмите **Control + Shift + 1**, выделите область, добавьте стрелку клавишей **A** и текст клавишей **T**. Нажмите **Enter**. Ниже показан тот же пример в Windows.

![Редактор ShareY с выделенной областью, стрелкой и подписью «Место встречи» на фото озера Морейн](docs/demo/editor.png)

1. Нажмите **Ctrl + Print Screen** и выделите область мышью.
2. Зажмите **Пробел** и отпустите кнопку мыши. Рамка останется на экране.
3. Обведите нужное место инструментом «Эллипс», добавьте стрелку и выберите «Текст на плашке» для подписи.
4. Нажмите **Enter**. В [готовом снимке](docs/demo/lake.png) останется только выделенная область с разметкой.

Для быстрого снимка без разметки просто отпустите кнопку мыши. **Print Screen** захватывает весь монитор, **Alt + Print Screen** — активное окно.

## Как скопировать текст с картинки

На Mac выберите снимок в галерее и нажмите **⌘T**. Для распознавания текста ShareY использует Apple Vision.

В Windows отметьте один снимок галочкой в левом верхнем углу. Нажмите **«Текст (OCR)»** на нижней панели или **Ctrl + T**. Выберите язык и нажмите «Копировать текст». Распознавание выполняется на компьютере и использует языки, установленные в Windows.

<details>
<summary><strong>Посмотреть результат распознавания обеих подписей</strong></summary>

| Снимок из галереи | Текст, который можно скопировать |
| --- | --- |
| [![Фрагмент с двумя подписями](docs/demo/lake.png)](docs/demo/lake.png) | [![Окно распознавания с текстом «Место встречи» и «Озеро Морейн»](docs/demo/ocr.png)](docs/demo/ocr.png) |

</details>

## Хранение и оформление в Windows

| Хранение снимков | Внешний вид |
| --- | --- |
| [![Выбор между компьютером, облаком и сохранением в обоих местах](docs/demo/storage.png)](docs/demo/storage.png) | [![Предпросмотр светлой темы Prism и галерея из 18 палитр](docs/demo/themes.png)](docs/demo/themes.png) |
| По умолчанию снимки остаются на компьютере. В разделе «После захвата» → «Облако и сервер…» можно настроить отправку в облако, на NAS или свой сервер. | Откройте «Внешний вид» → «Тема и цвета» → «Галерея тем». Наведите указатель на палитру для предпросмотра. Для светлого и тёмного режимов можно выбрать разные темы. |

Для мелкого текста в PDF или на веб-странице используйте рендеринг в повышенном разрешении. Для вкладок браузера понадобится [расширение ShareY Render](Browser/README.txt).

## Как запустить

**macOS** — распакуйте ZIP и переместите ShareY в «Программы». В системных настройках откройте **«Конфиденциальность и безопасность» → «Запись экрана и системного звука»**, включите ShareY и перезапустите приложение, если macOS предложит это сделать. После закрытия окна ShareY остаётся в строке меню. [Руководство для Mac](https://github.com/Bodring/ShareY/blob/codex/platform-sync/macOS/README.md)

**Windows** — выйдите из запущенной версии ShareY через значок в трее. Выберите один из двух вариантов.

| Вариант | Действие |
| --- | --- |
| Установщик | Запустите файл `.exe` и выберите новую или пустую папку для программы. |
| Portable | Распакуйте папку `ShareY` целиком и запустите `ShareY.exe`. Оставьте папку `engine` рядом с программой. |

Обе версии используют настройки из `%LOCALAPPDATA%\ShareY`. Контрольные суммы файлов Windows для 0.5.16 можно сверить с [SHA-256](https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-SHA256.txt).

У релиза 0.5.16 сохранился исходный тег `v0.5.16-preview`. В [руководстве](README.txt) описаны сочетания клавиш, профили захвата, настройки хранения и известные ограничения.

## Сборка из исходников

В `main` находится стабильная версия для Windows. Исходники 0.8.1 для обеих платформ доступны в [ветке предварительного выпуска](https://github.com/Bodring/ShareY/tree/codex/platform-sync).

```sh
git clone --branch codex/platform-sync https://github.com/Bodring/ShareY.git
cd ShareY
```

На Mac установите Xcode Command Line Tools со Swift 6 и SDK macOS 15 или новее. Выполните `bash macOS/build.sh`. Приложение появится в `macOS/dist/ShareY.app`. [Проверка сборок](https://github.com/Bodring/ShareY/blob/codex/platform-sync/docs/native-checks.md)

Для Windows x64 понадобятся PowerShell 7, .NET SDK 10 и LLVM-MinGW с утилитами `clang`, `clang++`, `windres` и `llvm-objdump` в `PATH`.

1. Откройте корневую папку выбранной ветки в PowerShell.
2. Скачайте Portable для своей ветки — [0.8.1 для codex/platform-sync](https://github.com/Bodring/ShareY/releases/download/v0.8.1-preview/ShareY-0.8.1-Portable-x64.7z) или [0.5.16 для main](https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Portable-x64.7z). Скопируйте содержимое `ShareY\engine` из архива в папку `engine` репозитория. В архиве находятся среда выполнения, библиотеки ShareX, FFmpeg и загрузчик LiteCapture.
3. Выполните команду сборки.

```powershell
.\src\build.ps1
```

Готовый файл `ShareY.exe` появится в корне репозитория. Для сборки со встроенным шрифтом GNF передайте параметр `-GnfDirectory` с путём к папке оригинального `GNF.ttf`. [Источник и SHA-256 шрифта](licenses/ShareY-examples.txt).

После сборки можно запустить проверки шрифтов и галереи.

```powershell
.\src\tests\integration.ps1
.\src\tests\gallery.ps1
```

## Лицензии

Я разрабатываю ShareY как независимый проект и использую компоненты [ShareX](https://github.com/ShareX/ShareX). Исходный код в `src` и `Browser` распространяется под [GPL-3.0](LICENSE). Условия использования сторонних библиотек, значков, звуков, фотографий и шрифтов приведены в [licenses](licenses/), [Fonts](Fonts/) и каталогах соответствующих наборов значков.

В демонстрации использованы фотографии озера Морейн (Garrett Parker, CC0) и северного сияния (vaidyanathan, CC BY-SA 4.0). [Источники фотографий и условия использования фрагментов](licenses/ShareY-examples.txt).
