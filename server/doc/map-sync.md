# Sending one character's map over GMCP

`Room.Info` still tells the mapper where you are. It owns movement,
doors and the immediate view. Keep handling `Room.Visibility` when you
can't see. The optional `DDMap 1` module sends remembered geography in
the background. Never feed its rows through the live room handler.
Receiving a map mustn't move the marker, advance a walk or run a command.

DD4 supplies the server and a disposable Lua test receiver here. Existing
DD-GUI installations continue to use their own maps. No client uploads a
map or gains a discovery through these requests.

## Which drawing covers this room?

When the client subscribes to both Room and DDMap, a visible
`Room.Info` includes a `map` object for the current room.

* `{"mode":"managed","area":"school","generation":1}` identifies a
  permitted drawing. Wait for a checked row with the same key, vnum and
  generation before placing the marker. The numeric area ID can change.
* `{"mode":"local","area":"midennir","generation":1}` means there is
  no published drawing here. Keep the key and generation for matching a
  learned crossing and for switching to a future drawing.
* `{"mode":"excluded"}` keeps this arrival off the saved map. It reveals
  no key or generation.

A hidden location still sends just `Room.Visibility` with `visible:false`.
Clients without DDMap keep the earlier packet shape. An absent field on
an older server gives no authority to replace a personal room or reopen
a previously withdrawn drawing. A slow transfer says nothing about where
the player is. Only a real arrival can change that.

## Confirming a walk

For visible directional crossings, Room.Info includes the reason in
arrival.cause. For instance, a push can produce a walk from 3700 in
direction d with cause push. The existing kind stays walk for walk,
push, follow, flee and fall. A climb has both kind and cause climb.
Learning a reliable link works the same way for all these crossings.

A speedwalk should advance only after it sends a direction and receives
the expected source, direction and destination with kind walk and cause
walk. Older servers can omit cause. They cannot distinguish a push from
an ordinary walk on the same link. A repeated room packet may just be a
door update. Check for an actual change of room. Portals have kind portal
with no direction. Match the issued command and its known endpoints.
Hidden, ambiguous and non-directional arrivals disclose no cause.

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

An immortal outside MAPTEST can send `DDMap.ShowAll` with the current
`session`. `DDMap.HideAll` returns to ordinary mapping. Each change resets
the previous session. The preview has `mode:"preview"`, `temporary:true`
and a disposable character key. Discard it on reset. The server checks
permissions, character and session again while sending. In preview, the
directory covers published areas. Unpublished areas still use local
mapping. Ordinary walks continue to count. The preview itself never
writes to exploration history or changes the compass.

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

Preview sessions alone can send a `p` row with the same fields as `e`.
It shows a stable, ordinary way on the drawing. Never route over it.
Use an earned `e` row in its place after a confirmed walk. Unlearned
secret passages and walls are omitted.

A drawn direction may append three 0/1 fields for off-page, above and bold,
then up to 64 pairs of east and north bend coordinates. Keep a cross-area
direction pending until the matching remote room and generation exist.
One crossing can teach both directions. DD4 checks that the opposite
exit is stable, leads straight back and isn't secret. It sends a
separate `e` row for each learned direction. Clients must wait for the
return row even when the two rooms look adjacent on the drawing.

Outside preview, only observed, placed rooms and the public Mud School starter are eligible.
Blind visits, imported-only records, Limbo and excluded rooms stay out.
A direction requires both endpoints and a stable learned crossing. School's
ordinary internal directions are public. The crossing to Midgaard still
has to be learned. The three school portals stay with the starter logic.
Temporary hints, current obstacles and live costs don't become history.

The server sends at most one frame per client per pulse and shares eight
slots in rotation. Each frame fits 3,072 bytes including Telnet framing.
A snapshot has up to 128 pages and a directory up to 512 areas. If a row
can't fit, DD4 refuses the copy. With plain DDMap 1, a discovery during
an area transfer triggers a fresh copy after acknowledgement.

## Keeping each area up to date

Clients that can stage and save changes should advertise **both**
`DDMap 1` and `DDMap.Delta 1`. For example, send
`Core.Supports.Add ["DDMap 1","DDMap.Delta 1"]`. Adding or removing
the extension starts a fresh session. The first copy of an area still
uses Begin, Page and End. Without the extension, DD4 keeps the original
snapshot behaviour and sends no Delta or repeat.

Once you've saved a copy and acknowledged it, remember its ID for that
world, character, session and area. A change fits in **one** frame.

```text
DDMap.Delta {"session":"...","id":"...","area":"midgaard","base":"...","layout":"2","revision":"4","data":"[\"e\",3005,\"n\",3001,1,\"\"]\n","checksum":...}
```

Here the character has learnt the way back from Temple Square. The row
adds only the northward link. Walking that way again usually needs no
map traffic. You still get the ordinary live room information.

1. Check the session and area. The `base` must match the last stored ID for
   that area. The new `id` must be fresh. The layout and discovery revisions
   may stay the same or increase. A jump in discovery revision is normal.
   Other areas and even a blind visit advance that counter.
2. Verify Adler-32 over the ASCII header
   `session|id|area|base|layout|revision`, one LF and the decoded row
   bytes, including their final LF. The header order differs from Begin.
3. Work on a staged layer. A complete `r` or `e` row adds or replaces its
   entry. A room uses its vnum and generation. A direction uses its
   source and direction letter. `["d",3001,"s"]` removes that direction.
   `["x",3005,1]` removes generation 1 of room 3005. Reject unknown
   removals, duplicate edits, generation conflicts and dangling links.
   Resolve removals of links before rooms and additions of rooms before
   links, regardless of wire order.
4. A crossing can update two areas. Hold the outgoing direction until the
   far room is confirmed in this session with the right generation.
   Recheck both ends when either area changes or becomes unavailable.
   Keep uncertain routes out of automatic walking.
5. Save the whole staged result before replacing the active layer. Send
   `DDMap.Ack` with the new ID only after success. If the same End or Delta
   arrives again, acknowledge the identical bytes without applying them
   twice. Reject different data that reuses an ID.

### Recovering a gap

On missing data, a wrong base, a bad checksum or a failed save, retain the
last good copy. Suspend routing through the area and send
`DDMap.Repair {"session":"...","id":"..."}` once. Use the active transfer
ID or the area's last confirmed ID. DD4 checks ownership and sends a
fresh permitted copy of just that area. If that also fails, stop and use
Get when ready to try again. Plain DDMap 1 clients can use Cancel and Get.
A withdrawn, previously confirmed layer can be named by `area` on
Unavailable for extension clients. Unknown requests disclose no area.

A missed Ack gets one identical End or Delta after twelve writable turns
(about three seconds at normal load). The repeat doesn't extend the
45-second timeout. If a new area needs its first copy, DD4 can cancel a
background transfer and return to it afterwards. Keep the last complete
copy when discarding staging. Repeated List requests are limited to once
per second. A running full copy already satisfies a Get for that area.

A reconnect or reboot starts a new session. Fetch a fresh copy of the
current area and use List and Get for others. An authenticated full copy
in a new session can have an older revision after a server backup was
restored. Preserve the displaced copy separately and accept the verified
replacement. Never use a Delta to roll back history or upload discoveries.

### Keeping movement fast

Movement records the source and the observed destination independently.
DD4 queues at most 32 changed rooms per area and coalesces all six ways
from a source. Too many changes or a Delta over 3,072 bytes falls back
to one area copy. The directory checks the sorted history lazily and
caches availability. Only one transfer owns page data per connection.
The server keeps a byte of visibility bits per room in each confirmed
drawing. Receipts and queues disappear with the session.

Live output and prompts go first. Map work shares a two-millisecond
target per game pulse across clients. Capture and encoding can pause
between rooms. DD4 seals the permitted room and direction masks before
paging and queues later discoveries separately. Layouts still load at
boot. The server-side redraw hook exercises corrections against a fixed
room roster. There is no live drawing editor or client command to change
the world.

## Reproducing the checks

Use an isolated Linux build and private Builder exports. The second folder
is optional and exercises all 155 areas. The five approved pilot files
take precedence over the temporary exports. The harness never logs in to
a running game.

The following commands require the local-only test suite, which is not tracked in Git.

```sh
make -C server/src -B
python3 server/tests/map_sync.py /private/pilots /private/all --capture /tmp/dd4-test-frames
lua5.1 server/tests/map_receiver.lua /tmp/dd4-test-frames/*.txt
```

The Lua check needs Mudlet's `yajl` library. Its input is synthetic. The
socket fixture uses the game's output path with a test writer. It includes
the public starter copy, a mid-transfer discovery and retry tests.
Keep updates.txt and oracle.txt together. Python and Lua compare each
accepted change with an independently requested full snapshot. The
optional rollback.txt fixture contains two synthetic logins for the same
saved identity, first at revision 3 and then at revision 1.
Keep captures outside Git. No real pfiles or drawn maps belong in a PR.
