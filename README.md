# Twelfth Man

Twelfth Man extends PES 2017 for the 4chan Cup. It can turn coach mode on by default, let one controller
run both teams, play the cutscenes of other competitions in exhibition matches, and make room for more
and larger stadiums. It is a DLL that the game loads by itself, plus a few Python tools for people who make mods.

It is made for versions 1.0.9.2 and 1.0.9.3 of the game. So far it has been tested only on Linux, under
Wine, and not on Windows.

## Install

1. Download `xinput1_3.dll` and `4cc.ini` from the
   [latest release](https://github.com/zocram4cc/twelfth-man/releases/latest).
2. Copy both into the folder that holds `PES2017.exe`.
3. Open `4cc.ini` in a text editor and set `enabled=1` under each feature you want. They all start
   switched off.

Changes you save in `4cc.ini` apply while the game runs. The exceptions are `[limits]` and `[main]`, which
switches the whole DLL on or off: they are read when the game starts. If a feature does not work, look in
`4cc.log`, which the DLL writes to the same folder.

To uninstall, delete `xinput1_3.dll`, `4cc.ini` and `4cc.log`. If you also used the
[memory patch](docs/tools.md#use-more-memory), undo it with `off`.

## Features

| Section in `4cc.ini` | What it does |
|---|---|
| `[coach]` | Turns coach mode on by default for every team that has a controller, in offline matches. With `assign_pads=1`, controller 1 gets the home team and controller 2 the away team. |
| `[onepad]` | Lets one controller run both teams, as long as it is the only one connected. Back+RB or F9 switches team. A small icon shows which team you have, and F8 hides it. |
| `[cup_final]` | Plays the cutscenes of other competitions in exhibition matches, see [Cutscenes](#cutscenes). |
| `[camera]` | Stops distant stands and pitch from being cut off in replays and cutscenes. |
| `[audience]` | Chooses the crowd for each stadium, see [Crowds](docs/crowds.md). |
| `[limits]` | Allows more and larger stadiums and models, see [Limits](docs/limits.md). |

### Cutscenes

With `[cup_final]` on, General Settings before a match has two more rows, **Cutscenes : Entrance** and
**Cutscenes : Full Time**. They offer cup finals with their own trophies, derbies, league titles,
promotion, relegation, retirement and more. Normal leaves the match as it is. A rematch skips the
entrance, and the full time scenes play only when a team wins.

[Cutscenes](docs/cutscenes.md) lists every choice and what it shows.

## For modders

- [Tools](docs/tools.md): add stadiums, let the game use more memory, change cutscenes and animations
- [Limits](docs/limits.md): what `[limits]` raises, and which sizes worked in the game
- [Crowds](docs/crowds.md): choose a crowd, and how the crowd files are built
- [Building the DLL](docs/building.md) on Linux and Windows
