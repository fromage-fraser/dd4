# Scribe

Scribe is a command line tool for generating area files from a more friendly source file format.
The script was created in the year 2000.

See the [Scribe manual](scribe.adoc) for the full syntax.

## Editing an area

Edit `server/area/scribe/<name>.src`. The MUD reads the generated
`server/area/<name>.are`. Archived areas use `scribe/inactive/` for sources
and `inactive/` for output. Keep the source and rebuilt area in the same
change. A rebuild replaces any edits made directly to the output.

Run these commands from the DD4 repository root with Python 3.10 or newer
and Perl on your path. On Linux use `python3` in place of `python`.

```sh
python builder/scribe/areas.py build eakos_city
python builder/scribe/areas.py check
```

You can give `build` several names, including `inactive/help_olc`, or use
`build --all` to rebuild the whole tree. Scribe compiles the selection in
temporary files first. If a source fails to compile, no area is replaced.
`check` compiles without installing anything. It spots missing partners,
misplaced sources and differences in data or formatting, allowing for
Windows and Unix line endings. Use `check eakos_city` for one area.

In the Docker development shell, run the same commands from
`/dd4-dev` using `python3 builder/scribe/areas.py`. The mounted builder
directory has the current compiler, even if the image is older.

## Importing an old area

For an area that has never had a source, import it once and review the
result before building. These commands assume you have added `myarea.are`.

```sh
python builder/scribe/are2src.py server/area/myarea.are
python builder/scribe/areas.py build myarea
python builder/scribe/areas.py check myarea
```

The importer chooses `server/area/scribe/myarea.src` and refuses to replace
an existing source by default. Use an explicit second path for a scratch
conversion. Reverse conversion cannot recover a builder's source comments.
Some older data uses editable `$native` blocks, occasionally a whole
`$native FILE`. Keep their end markers and the record order intact.
See the manual for direct Perl commands and round-trip checks.

## Player gateways

Add `no_gateway` alongside the existing room flags to ward a room against
Create Portkey and Nexus. For instance, `rf  safe no_gateway` compiles to
`1024|8388608`. These spells require a player and a warp stone. Scribe
rejects them in object spell slots.
