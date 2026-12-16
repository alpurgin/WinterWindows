# WinterWindows

[![Build](https://github.com/alpurgin/WinterWindows/actions/workflows/build.yml/badge.svg)](https://github.com/alpurgin/WinterWindows/actions/workflows/build.yml)
[![Release](https://img.shields.io/badge/release-0.2.0-blue)](https://github.com/alpurgin/WinterWindows/releases/latest)

Новогодний виджет для рабочего стола Windows 11. Снег падает поверх окон, накапливается на их видимых кромках и панели задач, а гирлянды и еловые ветви следуют за окнами при перемещении и изменении размера.

![WinterWindows](docs/images/winterwindows-preview.png)

## Возможности

- Падающий снег с ветром, вращением, разной скоростью и глубиной частиц.
- Снежные шапки на видимых участках окон и панели задач с учетом перекрытий.
- Сметание сугробов движением курсора с разлетающимися снежинками.
- Гирлянды с цветными или теплыми лампочками и плавным миганием.
- Процедурные еловые ветви с изогнутыми стеблями и тонкими иголками.
- Несколько мониторов, разный DPI, перемещение и изменение размеров окон.
- Готовые стили, системный трей, горячие клавиши и опциональный автозапуск.
- Прозрачные GPU-оверлеи: клики и клавиатура продолжают работать в исходных приложениях.

## Установка

Требуется **Windows 11 x64** и графический адаптер с Direct3D 11. .NET, Node.js и дополнительные runtime-компоненты не нужны.

1. Скачайте архив из [последнего релиза](https://github.com/alpurgin/WinterWindows/releases/latest).
2. Распакуйте `WinterWindows.exe` в отдельную папку.
3. Запустите приложение. Значок появится в системном трее.

Приложение не требует прав администратора для обычной работы. Настройки хранятся в `%LOCALAPPDATA%\WinterWindows\settings.json`.

Сборка пока не имеет цифровой подписи издателя, поэтому Windows SmartScreen может запросить дополнительное подтверждение перед первым запуском.

## Управление

| Действие | Команда |
| --- | --- |
| Открыть настройки | `Ctrl+Alt+S` или левый клик по значку в трее |
| Пауза / продолжить | `Ctrl+Alt+N` |
| Переключить стиль | `Ctrl+Alt+Shift+N` |
| Меню приложения | Правый клик по значку в трее |
| Смести снег | Быстро провести курсором по снежной шапке |

В настройках доступны интенсивность снега, ветер, накопление, яркость, FPS, гирлянды, ветви, мигание, сметание, режим активного окна и автозапуск.

## Сборка из исходников

Необходимы:

- Visual Studio 2022 или Build Tools 2022 с workload **Desktop development with C++**.
- Windows 10/11 SDK.
- CMake 3.24 или новее.

Сборка Release x64:

```bat
build.cmd
```

Результат: `build\Release\WinterWindows.exe`.

Создание portable-архива и SHA-256:

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package.ps1
```

Архив появится в `dist\` с именем `WinterWindows-<версия>-x64.zip`.

## Технологии

C++20, Win32, Direct2D, Direct3D 11, DXGI, DirectComposition, DWM и WinEvent Hooks. Приложение рисует собственные оверлеи и не внедряет DLL в другие процессы.

## Разработка и релизы

- [История изменений](CHANGELOG.md)
- [Заметки релиза 0.2.0](RELEASE_NOTES.md)
- GitHub Actions собирает проект для `main`, pull request и тегов `v*`.
- При публикации тега workflow создает GitHub Release и прикладывает ZIP с SHA-256.

## Лицензия

[MIT](LICENSE)
