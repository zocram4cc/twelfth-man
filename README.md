# Twelfth Man

A DLL and a few small tools for PES 2017 at the 4chan Cup (version 1.0.9.2 / 1.0.9.3).

## Install

1. Download `xinput1_3.dll` and `4cc.ini` from the
   [latest release](https://github.com/zocram4cc/twelfth-man/releases/latest).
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
| `[limits]` | More and larger stadiums and models, see [Limits](#limits). |

### Which crowd file the game picks

`common/bg/model/bg/audi/<folder>/<file>`: in the rain always `rain/audi_normal.xml`. Otherwise the
folder is the season (`summer` or `winter`) and the file `audi_normal.xml`, or `audi_liberta.xml` /
`audi_saudiarabia.xml` for matches of those competitions. `[audience]` replaces the file name.

A new crowd file can use the models of another folder with full paths, for example
`model/bg/audi/rain/model/r01.model`.

### Inside the crowd files

`audi_normal.xml` (who sits there, one per season) has a `<config>` with `<model path material>` lines,
in the game's files one chair and eight people, and one `<skeleton path>`. Paths starting with `./` are
relative to the file. The game's reader also knows elements that none of its files use. They are read from
the code and not tried in the game:

| Element | Attributes |
|---|---|
| `<animation>`, `<transition>` | `type`, `path`, and `id` for the second |
| `<prerender>` with `<info>` | `kind` (number of variations), `set`, `delay_anime`, `delay_frame` |
| `<anime_variation>`, `<prerender_variation>`, `<prerender_mask>` | `no`, `value`; lines with `no` not below `kind` are ignored |
| `<model_list>` | `no`, `index`, `value` |
| `<set>` | `no`, `index`, `start_slot`, `num` |

These lists grow as needed; the reader has no fixed maximum for them.

`audi/area/stNNN/audi_area.xml` (where they sit, one per stadium) has an `<audience>` with
`<audience path="./data/audiarea.bin"/>` and `<texture type path>` lines: `audi_illumination`, `audi_ambient`,
`audi_shade`, `audi_lightdir`, `audi_seat`, `audi_choreography1` and `2`, `audi_choreography_mask1` to `3`.
`%env%` in a path becomes the folder for the time and weather, such as `df` or `nf`. Without the
`<audience path>` line there is no crowd.

`audiarea.bin` (little endian, offsets from the start of the file):

| Where | What |
|---|---|
| 0 | two u32, mostly 1 and 1; meaning unknown |
| 8 | 12 u32: offsets of the parts of the stadium, 0 for an empty one |
| part + 2 | u8: number of blocks, so at most 255 (20 in the game's files) |
| part + 4 | u32 per block: its offset |
| block | 6 floats: a box around it (lowest, then highest corner) |
| block + 0x18 | u32: number of seating areas |
| block + 0x1c | the areas, 96 bytes each |

The parts are the four sides with three tiers each, from the pitch outwards: 0 to 2 at +z, 3 to 5 at -z,
6 to 8 at -x, 9 to 11 at +x. An area has a u32 (its number in the block), three floats between 0 and 1
(meaning unknown), 4 corners (3 floats each) and 4 texture positions (2 floats each).

The largest file in the game and the 4CC pack has 878 areas. 17,560 in one stadium worked, without
the DLL having to change anything.

## `tools/stadium_slots.py`: more stadiums

Adds stadiums to the four files that list them. The game has room for 40, with ids up to 63;
`[limits]` in `4cc.ini` makes that 255 with ids up to 255. A stadium that is listed but has no files
makes the match load forever, with or without this DLL.

## Limits

`[limits] enabled=1` in `4cc.ini` lifts the ones marked DLL. It is read when the game starts. Everything
here was tested in the game under Wine on Linux; **nothing was tested on Windows**.

| | Without | With | Lifted by |
|---|---|---|---|
| Stadiums | 40 | 255 (225 tested) | DLL |
| Stadium id | 63 | 255: the menu passes it on as one byte | DLL |
| Vertices in one mesh, stadium or player | 65,536 | 1,061,220 tested in a stadium, 66,072 on a player | DLL |
| Meshes in a match, stadium and players together | 1,152 | 32,752 (1,465 tested; without the DLL the same match shows players and pitch as giant shards) | DLL |
| Vertex buffers, index buffers, textures | 2,048 each | 32,752 each (not filled beyond 2,048 in a test) | DLL |
| Memory | 2 GB | 4 GB on 64-bit Windows | `tools/large_address.py` |

A mesh with more than 65,536 vertices needs 32-bit indices in the `.model` file: index type 2 in its face
record in place of type 1.

Sizes that work:

| | Works | Fails |
|---|---|---|
| Texture | 8192x8192; 16384x16384 with the memory patch | 16384x16384 without the patch: magenta |
| Textures of one stadium | 1 GB; 1.9 GB with the memory patch | 1.9 GB without the patch, when textures count against the 2 GB as they do on Windows: crash |
| Stadium model file | 328 MB with 7.6 million triangles | |
| Meshes in one stadium model | 1,089 | 2,089: crash, cause unknown |
| Bones in one mesh of a player | 64 | 72 and more: the game freezes or closes; split the mesh |
| Archive (`.cpk`) | 5.2 GB, with a file behind the first 5 GB | |

`tools/large_address.py PES2017.exe on` lets the game use more than 2 GB. It changes one bit in the file
header, which Windows reads before any DLL is loaded, so `4cc.ini` cannot do it. `off` puts it back.
Keep a copy of the exe.

An archive must not contain a file named `/placeholder`: the game then ignores the whole archive.

For comparison, the largest things in the 4CC pack: a player with 483,711 vertices, a player mesh with
65,307 vertices and one with 63 bones, a player model of 22 MB with 314,960 vertices.

### Distance and detail

Only the far limit of the camera cuts off parts of a stadium. `[camera] min_far` sets it: with 2000, signs
at 1,000 m were visible and one at 2,000 m was not; with 20000, signs up to 5,000 m were visible and one
at 8,000 m was not. A stadium mesh can have several detail levels in the file, but the game drew
the first one at every distance tried, up to 1,900 m.

### Fixed numbers the DLL leaves alone

The game has room for 21,097 players and 653 teams. Both numbers are compiled into more than 60 places
each, so they stay as they are.

## `tools/cutscenes.py`: which cutscene plays when

Turns the event tables (`common/demo/fixdemo/end/table_end.bin` and the other nine) into JSON and
back: which scenes a match event plays, and which files each scene uses. Also unpacks and packs the
`.fdc` scene files. The codes in `4cc.log`, such as `70015`, are the event codes in the table.
An edited table must replace the one in `Data/dt12_win.cpk`; a download cpk is read too late.

## `tools/gani.py`: cutscene animations

Turns a `.gani` file into JSON and back. Edited files go into a download cpk under their original
path, `common/demo/anime/FoxAnim/FixDemo/Animations/`.
