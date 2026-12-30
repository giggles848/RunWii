<p align="center"><img src="logo.png" alt="RunWii" width="512"></p>

A Wii port of the Flash game Run by player_03.

## Install

Unzip RunWii.zip to the root of your SD card or USB drive and start it from the
Homebrew Channel. Your progress and editor level are saved in `apps/RunWii`.

## Controls

Hold the Wii Remote sideways.

| | Wii Remote | Classic or Pro Controller | GameCube |
|---|---|---|---|
| Move | D-pad | D-pad or stick | D-pad or stick |
| Jump | 2 | A or B | A |
| Select | 2 | A | A |
| Back | 1 | B | B |
| Pause | + | + | START |
| Replay level | - | - | Z |
| Exit | HOME | HOME | "Wii Menu" on the main menu |

To pair a Wii U Pro Controller, press SYNC on the console, then SYNC on the controller.

## Building

You need devkitPPC, libogc and zlib (`pacman -S wii-dev ppc-zlib`). Run `make`,
or double-click `build.bat` on Windows.

## Credits

- Run by player_03 (Joseph Cloutier), art by xelaO (Alex Ostroff)
- Music: Space Theme, author unknown
- Gudea font by Agustina Mingote and Contrail One font by Sorkin Type, SIL OFL 1.1
- libogc, asndlib by Hermes, lwBT, wiiuse by Michael Laforest, libmad by
  Underbit, libfat and FatFs by ChaN, zlib

The MIT license covers the Wii port code only. The game, levels, art and music
belong to their authors. Library and font licenses are in `third-party-licenses.txt`.

## AI disclosure

Most of the Wii port code was written with the help of Claude, an AI assistant. Some of the documentation and on-screen text was also drafted with AI help.
