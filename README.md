# MacDesktop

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
- 15 widgets you can move and resize.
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