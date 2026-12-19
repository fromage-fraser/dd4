# Sending one character's map over GMCP

`Room.Info` still tells the mapper where you are. It owns movement,
doors and the immediate view. Keep handling `Room.Visibility` when you
can't see. The optional `DDMap 1` module sends remembered geography in
the background. Never feed its rows through the live room handler.
Receiving a map mustn't move the marker, advance a walk or run a command.

DD4 supplies the server and a disposable Lua test receiver here. Existing
DD-GUI installations continue to use their own maps. No client uploads a
map or gains a discovery through these requests.

## Getting started

Register the handlers before advertising support. Keep the usual Room
subscription. In Mudlet use the module manager, for example
`gmod.enableModule("DD-GUI", "DDMap")`. The wire equivalent is
`Core.Supports.Add ["DDMap 1"]`. Set replaces subscriptions, Add edits
them and Remove accepts names with or without a version. DD4 accepts
up to 256 entries per array. Removing DDMap or declining GMCP drops the
session. Clear staging when disconnecting or unsubscribing.

The server waits until a player has entered the world and can see.
It sends the normal room update first, then `DDMap.Ready`. If a package
reload missed Ready, send `DDMap.Hello {}` once for a new session.

```json
{"version":1,"world":"11111111111111111111111111111111","character":"22222222222222222222222222222222","session":"33333333333333333333333333333333","mode":"player","temporary":false}
```

Choose storage by **world and character together**. These opaque values
are distinct from the player's internal ID. Never send the ID from a
pfile. Session IDs change on reconnect. With `temporary:true`, keep a
disposable view for that session only. Level-one and other unsaved
characters start this way. A first successful save changes the identity
and triggers a fresh session. Immortals get a disposable `test` session
only while MAPTEST is on.

For a permanent installation set a stable, unique `DD4_MAP_INSTANCE`
in the server environment. Use a different value on a test clone.
Otherwise the world key depends on the hostname, port and area directory.
Moving or renaming any of these can select a different cache. The key
also incorporates `DD4_WORLD_ID`. Changing the environment identifier
doesn't rewrite saved exploration. Keep test player directories separate.

## What can the player request?

The current eligible area follows Ready automatically. DD4 also offers
a copy when you reach another known area. A visible room with no drawing
still gets normal gameplay and live room data. No coordinates are invented.

In these examples substitute the actual session, handle and snapshot ID.
They're 32 lowercase hexadecimal characters each.

```text
DDMap.List {"session":"..."}
DDMap.Get {"session":"..."}
DDMap.Get {"session":"...","handle":"..."}
DDMap.Ack {"session":"...","id":"..."}
DDMap.Cancel {"session":"...","id":"..."}
```

List gives a paged directory of areas available to this character.
Get with just a session asks for the current area. To fetch another area,
use its handle from this session's directory. An unknown handle and an
unavailable drawing both get `DDMap.Unavailable` with just the session.
Malformed commands, stale IDs and requests without authority are ignored.
Send one request at a time. The server holds one active copy, one extra
request and the latest arrival and refresh work. Requests use flat JSON
objects with plain string values and a 192-byte limit including the module.

## Receiving a copy

1. `DDMap.Begin` identifies the immutable copy. Check the current session
   and a fresh `id`. The header carries `kind` (area or list), `area`
   (key or empty for a list), `layout` (drawing revision or "0"),
   `revision` (character discovery sequence), and numeric totals for
   `pages`, `rooms`, `links`, `areas` and `bytes`. Both revisions are decimal
   strings. Keep them as strings to preserve 64-bit precision. Remember
   progress per area. Receiving one area says nothing about the others.
2. Each `DDMap.Page` has `session`, `id`, one-based `page` and `data`.
   Decode the outer JSON once. Data contains complete ASCII JSON rows,
   each ending in LF. Keep the exact decoded bytes for the checksum.
   Ignore identical repeats. Reject conflicts, missing or out-of-order
   pages, bad types, duplicate rooms or directions and invalid endpoints.
3. `DDMap.End` repeats the Begin fields and adds numeric `checksum`.
   Verify the header, counts and data byte length. For Adler-32 start
   with 1, hash the following ASCII fields separated by literal pipes
   with one final LF, then hash the data bytes in page order.
   The header is `session|id|kind|area|layout|revision`. Count only row
   bytes in `bytes`. An empty list has no pages. The checksum detects
   damage in transit and grants no authority.
4. Only replace the verified area's server layer after storage succeeds.
   Keep personal notes, avoids and manual placements separately. Then
   send Ack. On failure keep the last good copy, cancel that ID and retry
   just the missing area. If the server sends Cancel, discard that pending
   ID. An interrupted transfer expires after 45 seconds without progress.
5. A loss of sight, character change, body switch or MAPTEST reset ends
   authority. Discard pending work on `Room.Visibility` with `visible:false`,
   `DDMap.Reset` for this session or a new Ready. Reset includes only
   `session`. Keep already accepted data for its owner. Wait for a new
   Ready before requesting more.

### Row formats

| Tag | Fields in order after the tag |
| --- | --- |
| `a` | Area key, display name, session handle |
| `r` | Room vnum, generation, east, north, floor, sector number, title, shaded (0/1), landmark |
| `e` | Source vnum, direction (`n e s w u d`), destination vnum, destination generation, far area key (empty for local) |

A drawn direction may append three 0/1 fields for off-page, above and bold,
then up to 64 pairs of east and north bend coordinates. Keep a cross-area
direction pending until the matching remote room and generation exist.
Never infer the return direction.

Only observed, placed rooms and the public Mud School starter are eligible.
Blind visits, imported-only records, Limbo and excluded rooms stay out.
A direction requires both endpoints and a stable learned crossing. School's
ordinary internal directions are public. The crossing to Midgaard still
has to be learned. The three school portals stay with the starter logic.
Temporary hints, current obstacles and live costs don't become history.

The server sends at most one frame per client per pulse and shares eight
slots in rotation. Each frame fits 3,072 bytes including Telnet framing.
A snapshot has up to 128 pages and a directory up to 512 areas. If a row
can't fit, DD4 refuses the copy. A character who learns more about an area
during a transfer gets a fresh copy after acknowledging the first.

## Reproducing the checks

Use an isolated Linux build and private Builder exports. The second folder
is optional and exercises all 155 areas. The five approved pilot files
take precedence over the temporary exports. The harness never logs in to
a running game.

```sh
make -C server/src -B
python3 server/tests/map_sync.py /private/pilots /private/all --capture /tmp/dd4-test-frames
lua5.1 server/tests/map_receiver.lua /tmp/dd4-test-frames/*.txt
```

The Lua check needs Mudlet's `yajl` library. Its input is synthetic. The
socket fixture uses the game's output path with a test writer. It includes
the public starter copy, a mid-transfer discovery and retry tests.
Keep captures outside Git. No real pfiles or drawn maps belong in a PR.
