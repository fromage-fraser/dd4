# Loading private area drawings

DD4 reads Builder's DDMAP 1 and 2 files at startup. Approved rooms
can now collect [character exploration](character-exploration.md).
The drawings don't change movement permissions. EXITS and GMCP use
the character's own discoveries to name destinations. Without a layout,
ordinary sighted crossings can still teach a client map a direction.
Immortals can try a route with MAPTEST.

## Where the files go

Keep the approved runtime files in `server/area/layouts/`. This directory
is deliberately ignored by Git. A fresh clone or pull has no drawings.
Stage the approved files separately on a test installation. Keep the
complete files off public sites and out of client packages. Never copy
Builder drafts, reviews, backup files or player histories here.

Use the lowercase area filename without `.are` as the key. For example,
`school.are` uses `layouts/school.map` with `AREA school` inside it. Keep
the filename stable. Review the key and identity history before renaming
an area. Don't infer a match from its displayed title.

Check the boot log for the count and each accepted revision. Missing
files are expected only in a partial test. Check any missing live file.
A bad drawing gives the key, record number and reason.
Line zero means the file itself could not be used. Correct or remove that
one file and test again. The server keeps the last decision for the rest
of that boot. Never edit the world to make a drawing pass.

The existing deployment script recursively copies the area directory.
A Git pull cannot install or remove an ignored layout. Check the approved
file set on both sides before a release, including stale files. The
website's historical maps are separate.

## What the loader checks

`boot_db` calls `load_area_layouts` just after `fix_exits`, before any
area reset. The topology includes original destinations, numeric
placeholders, doors, secret exits, walls and signed shuffle rules.
The loader uses only room IDs already in DD4's room table for game
lookups. It checks the key, ownership, positions, generations, limits,
line styles, retirements, topology and whole-file checksum before
attaching the drawing. A checksum catches accidental changes. Install
files only from a trusted builder.

`room_layout(room)` returns a read-only entry or NULL for ordinary
mapping. Check `exclusion` before using any position. A custom line
styles an existing direction. Never use it to move a character. A
nonzero `shuffle` entry means the direction can move. Never use it for
a remembered route. The landmark and shading belong to the room and
must stay hidden until a later visibility check permits them.

DDMAP 2 adds two fields to placed ROOM rows after the level. The first
is 0 or 1 for shading. The second is a dash or the lowercase hex of
the UTF-8 landmark. Version 1 implies no shading or landmark. North,
east and up are positive. See DD Builder's `docs/map-format.md` for
the complete grammar.

## Running the pilot checks

On Linux, run these commands from a test checkout with the five
approved revision 2 pilot files available in a private directory.

The following commands require the local-only test suite, which is not tracked in Git.

```sh
make -C server/src -B
python3 server/tests/layouts.py /path/to/private/layouts
```

The test creates disposable copies of area data and the player skeleton.
It links a separate boot entry point to the game objects and opens no
network sockets. It counts rooms, directions and empty destinations from
the area data independently of the server loader.

## Reviewing a world change

Run these from the repository root. The first two need no private drawings.
The last two need a Linux build and private drawings.

The following commands require the local-only test suite, which is not tracked in Git.

```sh
python3 server/tests/world_inventory.py
python3 server/tests/world_inventory_test.py
python3 server/tests/map_sync.py /private/pilots /private/layouts
python3 server/tests/world_maps.py /private/layouts
```

The inventory follows area.lst and checks room ownership, generations,
exclusions, topology and cross-area destinations. A text edit alone leaves
the inventory alone. For a changed exit check the reverse direction too.
Keep intentional mazes and one-way exits. Review any reported change in
Builder and rerun the private tests. Only then run the inventory with
`--record`, inspect the diff and commit the updated baseline with the area.

An ordinary room starts at generation 1. Keep the generation when redrawing
the same room. Increase it before reusing its number. Put the new generation
in both the drawing and `server/area/map-identities.txt`. Include an
`exclude` line there even for a generation 1 staff or off-map room. The
drawing can go missing. The exception must still protect that room.
Restoring a previously excluded place calls for a fresh identity review.

The five-area test verifies restricted delivery even with every file present.
The world test enables the reviewed set in a temporary game. It checks every
room's position, shading and landmark, every permanent direction, withdrawal
and restoration. Captures contain undiscovered rooms. Keep them private.
See [release and recovery](../scripts/map-pilot.md) for the live checks.
