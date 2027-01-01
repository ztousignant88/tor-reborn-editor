# Build Standalone Project

Turns a project into a ZIP that other players extract beside the game. `standalone-project.dat` in it holds differences to
the untouched game, instructions and the author's own work, no complete game files. The other half, in C, is
`loader-source/steam/standalone`: it rebuilds exactly what `Package.rebuild` makes. `package.allowed` and `sa_allowed` there
have to stay the same rule.

**For a release:** build and publish the loader first, then set `PUBLISHED = True` in `__init__.py`. Until then every ZIP says
that it is a test build.

| File | What it does |
|---|---|
| `server.py` | The editor's side: what the window shows, the answers it remembers (`standalone.json` in the project's folder), one build at a time |
| `worker.py` | One build in a process of its own: titles, Apply's result, package, comparison, personal data, ZIP. Ends when the editor ends |
| `titles.py` | Draws map event titles side by side, before the build asks for them one by one |
| `mods.py` | The list of integrated mods a project uses. **A new switch in the editor has to get a line here** (`test_mods.py` says so) |
| `texts.py` | Read me, licence file, text for the mod page, file names |
| `private.py` | Looks for paths, the Windows user name and email addresses in the project and in every finished file |
| `installed.py` | A standalone mod beside the author's own game: Apply asks and moves it away, Restore originals leaves it alone |
| `opening.py` | The way back: a ZIP (or the mod beside the game) becomes a normal project |
| `credits.py` | Who made the mods a project was opened from or merged with, for the read me and the mod-page text |
| `clean_game.py` | The untouched game: originals checked against Steam's own SHA-1 list, from `Data`, the editor's backups or the merge bases. "Verify the game files in Steam first" if one is missing |
| `apply_result.py` | Everything "Apply" would write, computed without writing. Leaves out Rush Mode and Versus Mode |
| `containers.py` | The three kinds of stored files: raw, encrypted zip (`.dat`), `MLZ0`. Finds the picture in a sprite file |
| `delta.py` | Finds where every byte comes from (see below), writes and runs the steps |
| `pictures.py` | Pictures the editor draws from the game's own pictures, as recipes (see below); draws them exactly as the loader does |
| `package.py` | The file format, `build()`, `Package.rebuild()` with all checks |
| `stock-1.0.8.bin` | Name, size and SHA-1 of 12,067 game files (made from Steam's manifest) |
| `search-1.0.8.bin` | Search index over the whole game: checksums and positions only, no content. With a list of all 13,812 pictures |

## How a file is described

1. The same content was already there under another name: one step.
2. Against the game's version of the file, part by part: what is unchanged in place, then what moved. Every picture is a
   part of its own: first the same picture anywhere in the game, then the game's picture of the same name.
3. New files: the index says which game file they resemble most, then as 2.
4. Sprites: a colour table ("this colour becomes that one"), then figures cut from other sprites. New names are
   recognised by the outline, also when recoloured.
5. Figures of the hiring screen: cut-outs of the sprite they belong to.
6. What is left is looked up in all other game files and in the project's earlier files (index), then single texts by
   how they begin, short strips in blocks of 32 bytes, and gaps with the distances of their neighbours.
7. Empty areas and other repetitions: copied from the file itself.
8. The rest is the author's own data.

## Recipes for pictures

Special Class Change, class pictures of own characters, experience charms, the two AI buttons and Multiplayer have pictures
that the editor draws from the game's. Found by their names, they are written down as steps: take this picture, put together
this figure in these colours, smaller, recoloured, the author's picture on top, pack it (all in `pictures.py`). The results of
one file form a helper, a file of the package that is never written to disk (place 3); the real file copies from it.

- The recipes are not a second copy of the editor's arithmetic. `class_art`, `class_list_art` and `ai_choices_data` draw
  themselves, with a figure whose dots say where they stand (`watching`); so changes there need nothing here.
- A recipe is only used where its result is the same as in the real file. If one is wrong, the package gets bigger, never wrong.
- Packing 4 x 4 dots is written out once more, because Python's `sum()` rounds differently from version 3.12 on. In about 1 of
  20,000 blocks the editor's own result is another one; that block then goes along as own bytes.
- `DorgaluaXL00.roster.pak` needs no recipe: it is one copy of the player's file.

## Adding a mod to a project

Opening makes a project, then the editor's normal merge does the rest: `backend/project_merge.py` and its helpers.

| File | What it does |
|---|---|
| `project_merge.py` | The preview, the questions, saving, and the check with `apply_result.py` before a project is created |
| `project_merge_files.py` | One side of a merge: its files, read and written as tables |
| `project_merge_formats.py` | Tables, packs and text lists combined entry by entry |
| `project_merge_numbers.py` | New numbers for new things, and everything that points at them |
| `project_merge_integrated.py` | The numbers integrated mods need for themselves, from `tools/integrated-numbers.json` |
| `project_merge_story.py` | Chapters combined piece by piece |
| `project_merge_names.py` | Names for the questions |

**After adding or changing an integrated mod that uses numbers of its own:** run `tools/update_integrated_numbers.py --write`.
It turns each mod on by itself and writes down the numbers it takes (about a minute and a half).

## Format `standalone-project.dat`

`TORSTAND`, u32 format (1), u32 CRC-32 of the rest, then chunks: tag (4), u32 packed size, u32 size, zlib data.

| Chunk | Content |
|---|---|
| `INFO` | `key=value` lines: name, version, author |
| `GAME` | Files needed from the player's game: name, SHA-1 (12 bytes) as stored, size unpacked |
| `FILE` | Files to make: place (0 `Data`, 1 extra files and settings, 2 editor only, always last, 3 helper: no name, only a source for the files after it), name, kind, member name, size, SHA-1 (12 bytes), sizes of steps and own bytes |
| `NEWS` | New entries for `FileTable.bin`. The loader writes the table itself, because it knows the real sizes |
| `EDIT` | `project.json`, for opening in the editor |
| `BODY` | One per file, in order: steps, then own bytes |

Steps are varints, the lowest two bits say what: 0 own bytes, 1 copy, 2 move in the source, 3 change source or table.
Numbers of sources: even = game file, odd = earlier file of the package (the file itself is allowed). The steps of a helper
are others: the head of `pictures.py` lists them.

The settings (`menu-mods.ini`) are in the package too, since step 3: so nobody can mix the settings of one mod with the files
of another. Only `dinput8.dll` is a separate file in the zip.
