# The tools

The tools are in the `tools` folder of this repository, not in the release, and need Python 3. Run one
without arguments to see all its commands. None of them opens the game's `.cpk` archives, so you need
another program to take files out and put them back.

## Add stadiums

1. Extract the four files that list the stadiums into one folder, uncompressed. Run
   `python tools/stadium_slots.py` to see their names. Take them from the newest `.cpk` in the game's
   `download` folder that has them.
2. Run `python tools/stadium_slots.py list FOLDER` to see which ids are in use, then add the stadium under
   a free one: `python tools/stadium_slots.py add FOLDER 61 "Stadium name"`.
3. Put the four files back into that `.cpk`, and add the stadium's own files in folders named after the
   id, such as `st061`.

If a listed stadium has no files, its match loads forever. For more than 40 stadiums, or an id above 63,
switch on `[limits]` in `4cc.ini` too, see [Limits](limits.md).

## Use more memory

The game can use only 2 GB of memory, which very large textures can fill. This command lets it use up to
4 GB on 64-bit Windows:

    python tools/large_address.py PES2017.exe on

It changes the exe itself, so make a copy first. `off` in place of `on` undoes the change.

## Change cutscenes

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
