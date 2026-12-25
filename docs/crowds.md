# Crowds

Two files make up a crowd. One says who sits in the stands, the other where the seats are. You can choose
the first one in `4cc.ini`. The rest of this page describes what is inside both, for making your own.

## Choose a crowd

The file that says who sits there is `common/bg/model/bg/audi/<folder>/<file>`:

- In the rain it is always `rain/audi_normal.xml`.
- Otherwise the folder is `summer` or `winter`, and the file is `audi_normal.xml`. Two competitions have
  their own, `audi_liberta.xml` and `audi_saudiarabia.xml`.

`[audience]` in `4cc.ini` puts another file name in its place, for one stadium (`st016`) or for all the
others (`default`). The folder stays the same, so rain has settings of its own:

    [audience]
    enabled=1
    st016=audi_liberta.xml
    st016_rain=my_crowd.xml
    default=audi_liberta.xml
    default_rain=my_crowd.xml

## Who sits there: `audi_normal.xml`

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

## Where the seats are: `audi_area.xml`

Each stadium has a file `common/bg/model/bg/audi/area/stNNN/audi_area.xml`. Its `<audience>` element holds:

- `<audience path="./data/audiarea.bin"/>`, the file with the seats. Leaving it out probably means no
  crowd, which has not been tried.
- `<texture type path>` lines for `audi_illumination`, `audi_ambient`, `audi_shade`, `audi_lightdir`,
  `audi_seat`, `audi_choreography1` and `2`, and `audi_choreography_mask1` to `3`. In a path, `%env%`
  stands for the folder for the time of day and weather, such as `df` or `nf`.

## The seats themselves: `audiarea.bin`

The file is little endian, and its offsets count from the start of the file:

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
