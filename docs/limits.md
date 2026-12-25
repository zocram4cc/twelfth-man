# Limits

Set `enabled=1` under `[limits]` in `4cc.ini` and restart the game to raise the limits in this table.

| | Without | With | Most tested |
|---|---|---|---|
| Stadiums | 40 | 255 | 225 |
| Highest stadium id | 63 | 255 | 255 |
| Vertices in one mesh | 65,536 | no limit found | 1,061,220 in a stadium, 66,072 on a player |
| Meshes in a match, stadium and players together | 1,152 | 32,752 | 1,465 |
| Vertex buffers, index buffers and textures | 2,048 of each | 32,752 of each | not tested above 2,048 |

A mesh with more than 65,536 vertices needs 32-bit indices in its `.model` file. Its face record then has
index type 2 in place of 1.

## Sizes that were tried

The memory patch in this table is explained under [Use more memory](tools.md#use-more-memory).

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

## Distance and detail

The far limit of the camera decides how much of a distant stadium is drawn, and `min_far` under `[camera]`
in `4cc.ini` sets it. In a test stadium with signs at different distances, `min_far=2000` showed the one at
1,000 m but not the one at 2,000 m, and `min_far=20000` showed them up to 5,000 m but not at 8,000 m.

A stadium model can hold versions with less detail for use at a distance, but the game never used them at
any distance tried, up to 1,900 m.

## Players and teams

The game has room for 21,097 players and 653 teams, and `[limits]` does not change that.
