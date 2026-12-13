<p align="center">
  <img src="src/ShareY.svg" alt="" width="88" height="88">
</p>
<h1 align="center">ShareY</h1>
<p align="center">Снимки экрана, разметка и запись видео для Windows x64</p>
<p align="center">
  <a href="https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Setup-x64.exe"><strong>Скачать установщик</strong></a>
  · <a href="https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-Portable-x64.7z">Скачать Portable</a>
  · <a href="https://github.com/Bodring/ShareY/releases/tag/v0.5.16-preview">О версии 0.5.16-preview</a>
</p>

Нажмите **Ctrl + Print Screen**, выделите область и отпустите кнопку мыши, чтобы сделать снимок. Для разметки удерживайте **Пробел**, когда отпускаете кнопку. Добавьте стрелки, подписи или размытие и нажмите **Enter**.

## Возможности

- Захват области, окна или монитора. Запись в MP4 и GIF.
- Галерея с поиском, избранным и локальным распознаванием текста (OCR).
- Рендеринг страниц PDF и вкладок браузера в выбранном разрешении. Для вкладок понадобится [расширение ShareY Render](Browser/README.txt).
- Сохранение на компьютере по умолчанию. По желанию можно подключить облачную папку, WebDAV, HTTPS или rclone.

## Как запустить

Выйдите из запущенной версии ShareY через значок в трее. Выберите один из двух вариантов.

| Вариант | Действие |
| --- | --- |
| Установщик | Запустите файл `.exe` и выберите новую или пустую папку для программы. |
| Portable | Распакуйте папку `ShareY` целиком и запустите `ShareY.exe`. Оставьте папку `engine` рядом с программой. |

Обе версии используют настройки из `%LOCALAPPDATA%\ShareY`. Контрольные суммы файлов можно сверить с [SHA-256](https://github.com/Bodring/ShareY/releases/download/v0.5.16-preview/ShareY-0.5.16-SHA256.txt).

В [руководстве](README.txt) описаны сочетания клавиш, профили захвата, настройки хранения и ограничения предварительной версии.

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
