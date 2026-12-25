# Twelfth Man

Twelfth Man extends PES 2017 for the 4chan Cup. It can turn coach mode on by default, let one controller
run both teams, play cup-final cutscenes in exhibition matches, and make room for more and larger
stadiums. It is a DLL that the game loads by itself, plus a few Python tools for people who make mods.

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
[memory patch](#use-more-memory), undo it with `off`.

## Features

| Section in `4cc.ini` | What it does |
|---|---|
| `[coach]` | Turns coach mode on by default for every team that has a controller, in offline matches. With `assign_pads=1`, controller 1 gets the home team and controller 2 the away team. |
| `[onepad]` | Lets one controller run both teams, as long as it is the only one connected. Back+RB or F9 switches team. A small icon shows which team you have, and F8 hides it. |
| `[cup_final]` | Plays cup-final cutscenes in exhibition matches, see [Cup-final cutscenes](#cup-final-cutscenes). |
| `[camera]` | Stops distant stands and pitch from being cut off in replays and cutscenes. |
| `[audience]` | Chooses the crowd for each stadium, see [Crowds](#crowds). |
| `[limits]` | Allows more and larger stadiums and models, see [Limits](#limits). |

### Cup-final cutscenes

With `[cup_final]` on, General Settings before a match has two more rows, **Cutscenes : Entrance** and
**Cutscenes : Full Time**. Normal leaves the match as it is. Champions League, Europa League, Super Cup,
Copa Libertadores and AFC Champions League play the scenes of that cup's final, with its own trophy. A
rematch skips the entrance, so start a new match to see it.

## The tools

The tools are in the `tools` folder of this repository, not in the release, and need Python 3. Run one
without arguments to see all its commands. None of them opens the game's `.cpk` archives, so you need
another program to take files out and put them back.

### Add stadiums

1. Extract the four files that list the stadiums into one folder, uncompressed. Run
   `python tools/stadium_slots.py` to see their names. Take them from the newest `.cpk` in the game's
   `download` folder that has them.
2. Run `python tools/stadium_slots.py list FOLDER` to see which ids are in use, then add the stadium under
   a free one: `python tools/stadium_slots.py add FOLDER 61 "Stadium name"`.
3. Put the four files back into that `.cpk`, and add the stadium's own files in folders named after the
   id, such as `st061`.

If a listed stadium has no files, its match loads forever. More than 40 stadiums, or an id above 63,
also need `[limits]`.

### Use more memory

The game can use only 2 GB of memory, which very large textures can fill. This command lets it use up to
4 GB on 64-bit Windows:

    python tools/large_address.py PES2017.exe on

It changes the exe itself, so make a copy first. `off` in place of `on` undoes the change.

### Change cutscenes

`cutscenes.py` turns the tables that say which cutscene plays when into JSON and back:

    python tools/cutscenes.py export table_end.bin table_end.json
    python tools/cutscenes.py import table_end.bin table_end.json new.bin

There are ten tables, all in `Data/dt12_win.cpk` under `common/demo/fixdemo/`, such as
`end/table_end.bin` for the end of a match. An edited table has to replace the original in that archive,
because the game reads the `download` folder too late for it. The codes that `4cc.log` shows for
cutscenes, such as `70015`, are the ones in the tables. The tool also unpacks and packs the `.fdc` files
that a scene is made of.

`gani.py` does the same for the animations, which are `.gani` files. Edited ones go into a `.cpk` in the
`download` folder under their original path, `common/demo/anime/FoxAnim/FixDemo/Animations/`.

## Limits

`[limits]` raises these:

| | Without | With | Most tested |
|---|---|---|---|
| Stadiums | 40 | 255 | 225 |
| Highest stadium id | 63 | 255 | 255 |
| Vertices in one mesh | 65,536 | no limit found | 1,061,220 in a stadium, 66,072 on a player |
| Meshes in a match, stadium and players together | 1,152 | 32,752 | 1,465 |
| Vertex buffers, index buffers and textures | 2,048 of each | 32,752 of each | not tested above 2,048 |

A mesh with more than 65,536 vertices needs 32-bit indices in its `.model` file. Its face record then has
index type 2 in place of 1.

These sizes were tried in the game. For the memory patch, see [Use more memory](#use-more-memory).

| | Worked | Failed |
|---|---|---|
| One texture | 8192x8192, or 16384x16384 with the memory patch | 16384x16384 without the patch: shown in magenta |
| All textures of a stadium | 1 GB, or 1.9 GB with the memory patch | 1.9 GB without the patch: crash |
| Stadium model file | 328 MB, 7.6 million triangles | |
| Meshes in one stadium model | 1,089 | 2,089: crash, cause unknown |
| Bones in one player mesh | 64 | 72 or more: the game freezes or closes, so split the mesh |
| `.cpk` archive | 5.2 GB | |

The texture totals were measured with Wine set to count textures against the game's 2 GB, as Windows
probably does. With Wine's normal setting, 1.9 GB also loaded without the patch.

The game ignores a whole `.cpk` if it contains a file named `/placeholder`.

The far limit of the camera decides how much of a distant stadium is drawn, and `min_far` under `[camera]`
sets it. With `min_far=2000`, a sign 1,000 m away was visible and one at 2,000 m was not. With
`min_far=20000`, signs were visible up to 5,000 m, but not at 8,000 m. Lower detail levels in a stadium
model were never used, at any distance tried up to 1,900 m.

The game has room for 21,097 players and 653 teams, and `[limits]` does not change that.

## Crowds

Two files make up a crowd. One says who sits in the stands, the other where the seats are.

### Who sits there

The first file is `common/bg/model/bg/audi/<folder>/<file>`:

- In the rain it is always `rain/audi_normal.xml`.
- Otherwise the folder is `summer` or `winter`, and the file is `audi_normal.xml`. Two competitions have
  their own, `audi_liberta.xml` and `audi_saudiarabia.xml`.

`[audience]` puts another file name in its place, for one stadium or for all the others. The folder stays
the same, so rain has settings of its own:

    [audience]
    enabled=1
    st016=audi_liberta.xml
    st016_rain=my_crowd.xml
    default=audi_liberta.xml
    default_rain=my_crowd.xml

Inside the file, a `<config>` element holds one `<skeleton path>` line and a `<model path material>` line
for each model. The game's own files have one chair and eight people. A path that starts with `./` is
relative to the file, and a full path such as `model/bg/audi/rain/model/r01.model` can use a model from
another folder.

The game can also read the elements below, which none of its own files use. They come from reading its
code and have not been tried. There is no fixed limit on how many a file can have.

| Element | Attributes |
|---|---|
| `<animation>` | `type`, `path` |
| `<transition>` | `type`, `path`, `id` |
| `<prerender>` with `<info>` | `kind` (number of variations), `set`, `delay_anime`, `delay_frame` |
| `<anime_variation>`, `<prerender_variation>`, `<prerender_mask>` | `no` (must be below `kind`), `value` |
| `<model_list>` | `no`, `index`, `value` |
| `<set>` | `no`, `index`, `start_slot`, `num` |

### Where the seats are

Each stadium has a file `common/bg/model/bg/audi/area/stNNN/audi_area.xml`. Its `<audience>` element holds:

- `<audience path="./data/audiarea.bin"/>`, the file with the seats. Leaving it out probably means no
  crowd, which has not been tried.
- `<texture type path>` lines for `audi_illumination`, `audi_ambient`, `audi_shade`, `audi_lightdir`,
  `audi_seat`, `audi_choreography1` and `2`, and `audi_choreography_mask1` to `3`. In a path, `%env%`
  stands for the folder for the time of day and weather, such as `df` or `nf`.

`audiarea.bin` is little endian, and its offsets count from the start of the file:

| Where | What |
|---|---|
| 0 | two u32, unknown, mostly 1 |
| 8 | 12 u32: offset of each part of the stadium, 0 if empty |
| part + 2 | u8: number of blocks |
| part + 4 | u32 for each block: its offset |
| block | 6 floats: lowest and highest corner of a box around it |
| block + 0x18 | u32: number of seating areas |
| block + 0x1c | the seating areas, 96 bytes each |

The 12 parts are three tiers on each side of the pitch, counted outwards: 0 to 2 at +z, 3 to 5 at -z, 6 to
8 at -x and 9 to 11 at +x.

A seating area consists of:

- a u32, its number in the block
- three floats of unknown meaning
- four corners, three floats each
- four texture positions, two floats each

The largest file in the game and the 4CC pack has 878 areas, and a test with 17,560 worked.

## Build the DLL

- **Linux:** install the 32-bit MinGW-w64 compiler, `i686-w64-mingw32-g++`, and run `./build.sh`.
- **Windows:** install [MSYS2](https://www.msys2.org) and run `pacman -S mingw-w64-i686-gcc` in its shell.
  Then run `powershell -ExecutionPolicy Bypass -File build.ps1` in this folder. Any other 32-bit MinGW-w64
  g++ on your `PATH` works too, but Visual C++ does not.
