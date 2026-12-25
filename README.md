# PES 2017 4CC DLL

One DLL and a few small tools for PES 2017 (version 1.0.9.2 / 1.0.9.3).

## Install

1. Download `xinput1_3.dll` and `4cc.ini` from the
   [latest release](https://github.com/zocram4cc/pes17-4cc/releases/latest).
2. Copy both next to `PES2017.exe`.

The game loads the DLL by itself. Saved changes to `4cc.ini` apply while the game runs. What the DLL
did is written to `4cc.log`. To uninstall, delete the three files.

## Build it yourself

- Linux: run `./build.sh`. It needs `i686-w64-mingw32-g++`.
- Windows: install [MSYS2](https://www.msys2.org), run `pacman -S mingw-w64-i686-gcc` in its shell,
  then run `powershell -ExecutionPolicy Bypass -File build.ps1` in this folder. Any other 32-bit
  MinGW-w64 g++ on `PATH` works too. Visual C++ does not.

## What `4cc.ini` switches on

| Section | What it does |
|---|---|
| `[coach]` | Coach mode is on by default for every team that has a controller. |
| `[onepad]` | One controller runs both teams. Back+RB or F9 switches team, F8 hides the indicator. |
| `[audience]` | Crowd file per stadium, with separate keys for rain. |
| `[cup_final]` | Cup-final scenes in an exhibition match, before and after it, each with its own trophy and dressing. Chosen in the game: General Settings gets the rows **Cutscenes : Entrance** and **Cutscenes : Full Time** (Normal, Champions League, Europa League, Super Cup, Copa Libertadores, AFC Champions League). Works after 90 minutes, extra time and penalties. A rematch skips the entrance. The 4CC pack brings its own textures for the Champions League, Europa League and AFC trophies; their shapes are the game's. |
| `[camera]` | Far stands and pitch are no longer cut off in replays and cutscenes. |

### Which crowd file the game picks

`common/bg/model/bg/audi/<folder>/<file>`: in the rain always `rain/audi_normal.xml`. Otherwise the
folder is the season (`summer` or `winter`) and the file `audi_normal.xml`, or `audi_liberta.xml` /
`audi_saudiarabia.xml` for matches of those competitions. `[audience]` replaces the file name.

A new crowd file can use the models of another folder with full paths, for example
`model/bg/audi/rain/model/r01.model`.

## `tools/stadium_slots.py`: more stadiums

Adds stadiums to the four files that list them. The game has room for 40, with ids up to 63.
Size was not a limit in testing: a stadium with 490 MB of textures loaded (under Wine).

## `tools/cutscenes.py`: which cutscene plays when

Turns the event tables (`common/demo/fixdemo/end/table_end.bin` and the other nine) into JSON and
back: which scenes a match event plays, and which files each scene uses. Also unpacks and packs the
`.fdc` scene files. The codes in `4cc.log`, such as `70015`, are the event codes in the table.
An edited table must replace the one in `Data/dt12_win.cpk`; a download cpk is read too late.

## `tools/gani.py`: cutscene animations

Turns a `.gani` file into JSON and back. Edited files go into a download cpk under their original
path, `common/demo/anime/FoxAnim/FixDemo/Animations/`.
