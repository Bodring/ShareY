<p align="center">
  <img src="src/ShareY.svg" alt="" width="88" height="88">
</p>
<h1 align="center">ShareY</h1>
<p align="center">Снимки экрана, разметка и запись видео для Windows x64</p>
<p align="center">
  <a href="https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Setup-x64.exe"><strong>Скачать установщик</strong></a>
  · <a href="https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Portable-x64.7z">Скачать Portable</a>
  · <a href="https://github.com/Bodring/ShareY/releases/tag/v0.5.16-preview">Релиз 0.5.16</a>
  · <a href="docs/appearance/README.md">Галерея тем</a>
</p>

## ShareY и ShareX в трее

В нашем тесте ShareY занимала **на 92,8% меньше ОЗУ в покое**. Полный рабочий набор составил 14,74 МиБ против 204,19 МиБ у ShareX. При запуске в трей ShareY дошла до первого ожидания ввода за **37,0 мс**, ShareX — за 214,7 мс.

[![В покое у ShareY и ShareX соответственно 14,74 и 204,19 МиБ ОЗУ, из них 1,83 и 80,10 МиБ принадлежат только процессу. Время до первого ожидания ввода составляет 37,0 и 214,7 мс.](docs/performance/tray.png)](docs/performance/README.md)

Показаны медианы шести запусков на одном ПК с Windows 11. Пиковый расход ОЗУ и скорость создания снимка в этот тест не входили. [Условия теста, исходные данные и скрипты](docs/performance/README.md)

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

![Редактор ShareY с выделенной областью, стрелкой и подписью «Место встречи» на фото озера Морейн](docs/demo/editor.png)

1. Нажмите **Ctrl + Print Screen** и выделите область мышью.
2. Зажмите **Пробел** и отпустите кнопку мыши. Рамка останется на экране.
3. Обведите нужное место инструментом «Эллипс», добавьте стрелку и выберите «Текст на плашке» для подписи.
4. Нажмите **Enter**. В [готовом снимке](docs/demo/lake.png) останется только выделенная область с разметкой.

Для быстрого снимка без разметки просто отпустите кнопку мыши. **Print Screen** захватывает весь монитор, **Alt + Print Screen** — активное окно.

## Как скопировать текст с картинки

В галерее отметьте один снимок галочкой в левом верхнем углу. Нажмите **«Текст (OCR)»** на нижней панели или **Ctrl + T**. Выберите язык и нажмите «Копировать текст». Распознавание выполняется на компьютере и использует языки, установленные в Windows.

![Галерея ShareY с выбранным снимком озера и кнопкой «Текст (OCR)» на нижней панели](docs/demo/gallery.png)

<details>
<summary><strong>Посмотреть результат распознавания обеих подписей</strong></summary>

| Снимок из галереи | Текст, который можно скопировать |
| --- | --- |
| [![Фрагмент с двумя подписями](docs/demo/lake.png)](docs/demo/lake.png) | [![Окно распознавания с текстом «Место встречи» и «Озеро Морейн»](docs/demo/ocr.png)](docs/demo/ocr.png) |

</details>

## Что ещё умеет ShareY

| Панель редактора | Видео и GIF |
| --- | --- |
| [![Настройка порядка и видимости 22 инструментов](docs/demo/toolbar.png)](docs/demo/toolbar.png) | [![Параметры записи MP4 и GIF, частота кадров и ограничение ширины](docs/demo/recording.png)](docs/demo/recording.png) |
| В разделе «Захват области» нажмите «Настроить панель». Оставьте нужные инструменты и перетащите их в удобном порядке. | **Shift + Print Screen** запускает запись MP4 без звука, **Ctrl + Shift + Print Screen** — GIF. Нажмите **Enter**, чтобы сохранить запись, или **Esc**, чтобы отменить. |

| Хранение снимков | Внешний вид |
| --- | --- |
| [![Выбор между компьютером, облаком и сохранением в обоих местах](docs/demo/storage.png)](docs/demo/storage.png) | [![Предпросмотр светлой темы Prism и галерея из 18 палитр](docs/demo/themes.png)](docs/demo/themes.png) |
| По умолчанию снимки остаются на компьютере. В разделе «После захвата» → «Облако и сервер…» можно настроить отправку в облако, на NAS или свой сервер. | Откройте «Внешний вид» → «Тема и цвета» → «Галерея тем». Наведите указатель на палитру для предпросмотра. Для светлого и тёмного режимов можно выбрать разные темы. |

Для мелкого текста в PDF или на веб-странице используйте рендеринг в повышенном разрешении. Для вкладок браузера понадобится [расширение ShareY Render](Browser/README.txt).

## Как запустить

Для macOS 15 и новее доступна [предварительная сборка из исходников](macOS/README.md).

Разработчикам пригодятся [таблица функций Windows и macOS](docs/feature-matrix.md), [план синхронизации](docs/sync-plan.md) и [инструкции по проверке сборок](docs/native-checks.md).

Выйдите из запущенной версии ShareY через значок в трее. Выберите один из двух вариантов.

| Вариант | Действие |
| --- | --- |
| Установщик | Запустите файл `.exe` и выберите новую или пустую папку для программы. |
| Portable | Распакуйте папку `ShareY` целиком и запустите `ShareY.exe`. Оставьте папку `engine` рядом с программой. |

Обе версии используют настройки из `%LOCALAPPDATA%\ShareY`. Контрольные суммы файлов можно сверить с [SHA-256](https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-SHA256.txt).

У релиза 0.5.16 сохранился исходный тег `v0.5.16-preview`. В [руководстве](README.txt) описаны сочетания клавиш, профили захвата, настройки хранения и известные ограничения.

## Сборка из исходников

Для Windows x64 понадобятся PowerShell 7, .NET SDK 10 и LLVM-MinGW с утилитами `clang`, `clang++`, `windres` и `llvm-objdump` в `PATH`.

1. Клонируйте репозиторий и откройте его корневую папку в PowerShell.
2. Скачайте [Portable 0.5.16](https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Portable-x64.7z). Скопируйте содержимое `ShareY\engine` из архива в папку `engine` репозитория. В архиве находятся среда выполнения, библиотеки ShareX, FFmpeg и загрузчик LiteCapture.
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

ShareY — независимый проект на основе компонентов [ShareX](https://github.com/ShareX/ShareX). Исходный код в `src` и `Browser` распространяется под [GPL-3.0](LICENSE). Условия использования сторонних библиотек, значков, звуков, фотографий и шрифтов приведены в [licenses](licenses/), [Fonts](Fonts/) и каталогах соответствующих наборов значков.

В демонстрации использованы фотографии озера Морейн (Garrett Parker, CC0) и северного сияния (vaidyanathan, CC BY-SA 4.0). [Источники фотографий и условия использования фрагментов](licenses/ShareY-examples.txt).
