# Scribe

Scribe is a command line tool for generating area files from a more friendly source file format.
The script was created in the year 2000.

See the [Scribe manual](scribe.adoc) for the full syntax.

## Converting an area

From this directory, use fresh output paths. Keep the original files
until you have checked the result.

```sh
perl scribe.pl example.src example.are
python3 are2src.py example.are roundtrip.src
perl scribe.pl roundtrip.src roundtrip.are
```

On Windows you can use `py -3` in place of `python3`. The converter checks
the rebuilt area and keeps native sections where editing them as regular
Scribe fields would change the result.

## Player gateways

Add `no_gateway` alongside the existing room flags to ward a room against
Create Portkey and Nexus. For instance, `rf  safe no_gateway` compiles to
`1024|8388608`. These spells require a player and a warp stone. Scribe
rejects them in object spell slots.
