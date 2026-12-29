# MacDesktop

**English** | [Русский](#macdesktop-на-русском)

A macOS-style desktop for Windows 10 and 11: dock, menu bar, Dynamic Island, widgets, live wallpapers, and its own Files, Notes and Calculator. It runs on top of Windows. Explorer is never replaced, and the usual desktop comes back when you quit.

![The desktop](docs/desktop.png)

## Install

Open PowerShell, paste this line and press Enter:

```powershell
irm https://raw.githubusercontent.com/beho70126-jpg/MacDesktop/main/install.ps1 | iex
```

It downloads the latest installer, checks its SHA-256 sum and opens it. You can read [install.ps1](install.ps1) first.

Or download `MacDesktop-Setup.exe` from [Releases](../../releases/latest) and run it. The program is not signed, so Windows may show a SmartScreen warning. The sum is in `SHA256.txt` next to it.

To try it without installing, download `MacDesktop.exe` from the same page and run it. It is the same file under another name, so the sum is the same.

Pick a language, a mode and a folder in the installer. Administrator rights are not needed. To update, repair or remove MacDesktop, run the installer again.

Requires 64-bit Windows 10 (1703 or newer) or Windows 11.

Languages: English, German, Slovak, Ukrainian, Russian, Chinese.

## Features

- A dock with your open and pinned programs, window previews and auto-hide.
- Four styles of the menu bar, a control centre and the Windows tray icons.
- An app menu on the Win key.
- 15 widgets you can move and resize, or stack in one place.
- Full-screen player and a volume slider in Dynamic Island.
- Wallpapers from pictures, GIFs and videos, played by the graphics card.
- Several monitors: the same on each, or with their own widgets, background and dock.
- Game mode: in a full-screen game the interface leaves the screen and uses less of the computer.

| | |
|---|---|
| ![App menu](docs/start-dark.png) | ![Control centre](docs/controls.png) |
| ![Widgets](docs/gadgets.png) | ![Dynamic Island](docs/island.png) |
| ![Dock on the right](docs/right.png) | ![Notes](docs/notes-dark.png) |
| ![First start](docs/hello.png) | ![Monitors](docs/monitors.png) |

## If something goes wrong

Hold Ctrl+Alt+Shift+W for three seconds: MacDesktop closes and removes itself from startup. Other ways are in [RECOVERY.md](RECOVERY.md).

## Build

You need MSYS2 with the UCRT64 compiler (`mingw-w64-ucrt-x86_64-gcc`) and `C:\msys64\ucrt64\bin` in `PATH`.

```powershell
.\build.ps1
```

The result is `build\MacDesktop.exe`. The tests are `test-ui.ps1`, `test-windows.ps1`, `test-motion.ps1` and `test-install.ps1`.

The full manual ([README.txt](README.txt)) and the design notes ([spec.md](spec.md)) are in Russian.

## Not tested yet

- A real second monitor. It was only simulated.
- Everyday use on a real Windows 10 computer.
- An antivirus scan.

## Credits

Weather: [Open-Meteo](https://open-meteo.com/) (CC BY 4.0). Cities: [GeoNames](https://www.geonames.org/) (CC BY 4.0).

This project is not affiliated with Apple or Microsoft. macOS and Dynamic Island are trademarks of Apple, Windows is a trademark of Microsoft.

---

# MacDesktop на русском

Рабочий стол в стиле macOS для Windows 10 и 11: док, верхняя панель, Dynamic Island, виджеты, живые обои, а ещё свои «Файлы», «Заметки» и «Калькулятор». Программа работает поверх Windows. Проводник она не заменяет, а после выхода возвращается обычный рабочий стол.

## Установка

Открой PowerShell, вставь эту строку и нажми Enter:

```powershell
irm https://raw.githubusercontent.com/beho70126-jpg/MacDesktop/main/install.ps1 | iex
```

Команда скачает последний установщик, сверит его сумму SHA-256 и откроет его. Сначала можно посмотреть сам [install.ps1](install.ps1).

Или скачай `MacDesktop-Setup.exe` со страницы [Releases](../../releases/latest) и запусти. Программа не подписана, поэтому Windows может показать предупреждение SmartScreen. Сумма лежит рядом, в `SHA256.txt`. Качать его для установки не нужно.

Чтобы попробовать без установки, скачай оттуда же `MacDesktop.exe` и запусти. Это тот же файл под другим именем, поэтому и сумма у него та же.

В установщике выбери язык, режим и папку. Права администратора не нужны. Чтобы обновить, починить или удалить MacDesktop, запусти установщик ещё раз.

Нужна 64-битная Windows 10 (1703 или новее) или Windows 11.

Языки: русский, украинский, английский, немецкий, словацкий, китайский.

## Возможности

- Док с открытыми и закреплёнными программами, просмотром окон и автоскрытием.
- Четыре вида верхней панели, центр управления и значки из трея Windows.
- Меню программ по клавише Win.
- 15 виджетов, которые можно двигать, менять в размере и складывать в стопку.
- Плеер на весь экран и ползунок громкости в Dynamic Island.
- Обои из картинок, GIF и видео. Видео проигрывает видеокарта.
- Несколько мониторов: везде одно и то же или на каждом свои виджеты, фон и док.
- Игровой режим: в игре на весь экран интерфейс убирается и меньше нагружает компьютер.

## Если что-то пошло не так

Держи Ctrl+Alt+Shift+W три секунды: MacDesktop закроется и уберёт себя из автозапуска. Другие способы описаны в файле [ВОССТАНОВЛЕНИЕ.txt](%D0%92%D0%9E%D0%A1%D0%A1%D0%A2%D0%90%D0%9D%D0%9E%D0%92%D0%9B%D0%95%D0%9D%D0%98%D0%95.txt).

## Сборка

Нужен MSYS2 с компилятором UCRT64 (`mingw-w64-ucrt-x86_64-gcc`) и папка `C:\msys64\ucrt64\bin` в `PATH`.

```powershell
.\build.ps1
```

Готовый файл: `build\MacDesktop.exe`. Тесты: `test-ui.ps1`, `test-windows.ps1`, `test-motion.ps1` и `test-install.ps1`.

Подробная инструкция: [README.txt](README.txt). Как всё устроено: [spec.md](spec.md).

## Что ещё не проверено

- Настоящий второй монитор. Он проверялся только в имитации.
- Повседневная работа на настоящем компьютере с Windows 10.
- Проверка антивирусом.

## Источники

Погода: [Open-Meteo](https://open-meteo.com/) (CC BY 4.0). Города: [GeoNames](https://www.geonames.org/) (CC BY 4.0).

Проект не связан с Apple и Microsoft. macOS и Dynamic Island — товарные знаки Apple, Windows — товарный знак Microsoft.
