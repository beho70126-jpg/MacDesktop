# MacDesktop

Делает рабочий стол Windows 10 и 11 похожим на macOS: док, верхняя панель, Dynamic Island, виджеты, живые обои, свои «Файлы», заметки и калькулятор. Работает поверх Windows. Проводник не заменяется, а при выходе всё возвращается как было.

*A macOS-style desktop for Windows 10 and 11: dock, menu bar, Dynamic Island, widgets and live wallpapers. The interface is available in English, German, Slovak, Ukrainian, Russian and Chinese.*

![Рабочий стол](previews/01-desktop.png)

## Установка

1. Скачайте `MacDesktop-Setup.exe` из раздела [Releases](../../releases/latest).
2. Выберите язык, режим и папку. Права администратора не нужны.

У программы нет цифровой подписи, поэтому Windows может показать предупреждение SmartScreen. Контрольная сумма лежит рядом, в `SHA256.txt`.

Нужна Windows 10 (1703 или новее) или Windows 11, 64 бита.

## Что есть

- Док только с открытыми и закреплёнными программами, превью окон, автоскрытие.
- Верхняя панель четырёх видов, пункт управления, значки трея.
- Меню программ по клавише Win.
- 15 виджетов, которые можно двигать и менять по размеру.
- Обои: картинки, GIF и видео. Кадры показывает видеокарта.
- Несколько мониторов: одинаковые или со своими виджетами, фоном и доком на каждом.
- Игровой режим: в полноэкранной игре программа уходит с экрана и снижает нагрузку.

| | |
|---|---|
| ![Меню программ](previews/21-start-dark.png) | ![Пункт управления](previews/09-controls.png) |
| ![Виджеты](previews/42-gadgets.png) | ![Dynamic Island](previews/24-island.png) |
| ![Док справа](previews/02-right.png) | ![Мониторы](previews/64-monitors.png) |

Все возможности и ограничения описаны в [README.txt](README.txt), устройство программы в [spec.md](spec.md).

## Если что-то пошло не так

Запустите [Rescue/rescue.bat](Rescue/rescue.bat): он остановит MacDesktop и вернёт панель задач. Подробности в [ВОССТАНОВЛЕНИЕ.txt](ВОССТАНОВЛЕНИЕ.txt).

## Сборка

Нужен MSYS2 с набором UCRT64 (`mingw-w64-ucrt-x86_64-gcc`), папка `C:\msys64\ucrt64\bin` должна быть в `PATH`.

```powershell
.\build.ps1
```

Готовый файл: `build\MacDesktop.exe`. Тесты: `test-ui.ps1`, `test-windows.ps1`, `test-motion.ps1`, `test-install.ps1`.

## Не проверено

- Настоящий второй монитор: он проверялся только имитацией.
- Живая работа на Windows 10.
- Проверка антивирусом.

## Данные

Погода: [Open-Meteo](https://open-meteo.com/) (CC BY 4.0). Города: [GeoNames](https://www.geonames.org/) (CC BY 4.0).

Проект не связан с Apple и Microsoft. macOS и Dynamic Island принадлежат Apple, Windows принадлежит Microsoft.