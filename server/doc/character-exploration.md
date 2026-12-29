# Character saves and exploration

DD4 keeps the character's identity in the pfile. The character can change
names or use a different client without having to discover the world again.
The server remembers ordinary visits for text and GMCP players even
before a drawing is available. Discoveries belong to the character.
The client decides how to store and display its own map.
A client that opts into [DDMap 1](map-sync.md) can also request the part
of an area this character knows. With `DDMap.Delta 1` as well, the client
can receive just the new rooms and directions. A missed change can be
repaired one area at a time. Receipts only last for the session. They
don't change the pfile, vault or saved discovery format.

## What happens when you play

An existing character gets a random 128-bit ID on the first successful
save after entering the game. Look for a single `*CharId` line under
`#PLAYER`. The ID is an internal identifier. Keep it private. A new player
can accumulate knowledge in memory at level one. Nothing persists until
they're eligible to save at level two. NPCs don't get IDs.

Before the password check DD4 reads the ordinary character data. It waits
until the character enters the game to open their history. A reconnect
returns to the same in-memory character. Its discoveries can be newer than
the disk copy. Never copy an ID to make a second character. DD4 blocks
map access for a duplicate that logs in while the original is present.
Offline copies still need to be checked by the administrator.

If the ID starts with `a7`, look in `player/exploration/a7/`. The full ID
followed by `.map` is the current snapshot. Its predecessor ends in
`.map.bak`. Empty histories cost no file. The game creates the private
directories on demand. Give the game user write access under `player/`.
Use a local Linux filesystem with hard links, atomic rename and file and
directory sync. Run one writer for each player tree.

## What DD4 remembers

A room has an area key, vnum and generation. The default generation is
1. Keep exceptions in `area/map-identities.txt` so they survive taking
down a drawing. For example, `midennir 3504 2 room` would mark a new
room replacing the old 3504. Use `exclude` in the last column to keep a
room off the map. These are examples only. Publish any changes with
matching generations and exclusions in the drawing. A conflicting
drawing is refused. Invalid identity data suspends discovery. Keep
retirement history for reconciliation. Redrawing a room doesn't change
its identity.

Four independent bits record visits, observations, accepted imports and
starter knowledge. Imported knowledge alone conveys no visit credit.
An exit is a separate directed fact. Both endpoints have to be known.
The game checks the destination against the current stable exit before
returning a match. It stores the return separately and skips shuffled exits.
Callers still have to decide what the character can see or learn. A
recorded connection doesn't grant passage or reveal a currently hidden
exit.

Repeated discoveries don't advance the revision. A change schedules a
checkpoint after 60 seconds. Each second the game processes up to one
due character. An ordinary save also writes pending changes. A successful
pfile save must establish the ID before any map can be published.
A hard stop can lose changes since the last successful save.

## When a room counts

Arriving counts as a visit. Seeing the surroundings makes the room
observed. If you're blind, asleep, stunned, link-dead or in pitch
darkness, the visit still counts. Once you can see again in that room,
a look, reconnection or the next one-second check finishes the observation.
You keep what you knew before. Infrared alone doesn't let you see a dark
room. Vampires, Fly form and HOLYLIGHT use the ordinary LOOK exceptions.

If you can see both rooms when you cross, you learn the way through.
Walking, following, riding, fleeing, being pushed, climbing and falling
through successive rooms all qualify. Recovering your sight later
doesn't fill in a missed route.

DD4 also checks the opposite exit on arrival. Walk east and you'll learn
the way west if it's stable, leads straight back and isn't secret. If an
older map only has the eastward link, walking east again fills in the
missing return. You have to cross a secret exit from its own side to
learn it. Seeing it temporarily doesn't count. Knowing the way doesn't
unlock a door or make a drop safe.

Recall, portals, teleportation, confused movement, Soar, scripted transfers
and tournament placement can reveal the arrival room without a route.
If a greeting sends you straight on, you can learn both the room you
entered and the room where you ended up. A mobile's own movements don't
count for you.

The server checks your actual starting room at login and your final
destination after death. It ignores idle Limbo, administrative moves,
switched bodies, failed moves, scans and remote looks. When adding new
travel code, use `exploration_move()` for the actual crossing after the
usual travel checks. Leave temporary placement on the low-level room
functions. For a multi-step internal placement, call `exploration_arrive()`
once at the end. Don't infer a journey from a client message.

## Which exits can I see?

Use `can_observe_room()` for the character's surroundings and
`exit_view()` for each direction. Both are read-only. Keep the checks
for movement, spotting a creature and reading the room separate.

* A hidden way is absent. Deliberately trying it still works as usual.
* Clairvoyance can reveal a direction while the room is visible. It
  doesn't give away the mechanism or create a permanent connection.
* You can see an ordinary way out and any obvious obstacle. DD4 withholds
  the destination until you know that stable direction and its far end.
  The Mud School's internal starter routes are public.
* Shuffled directions stay temporary. Walking across a boundary where
  only one area has a drawing can teach the crossing. A matching drawing
  can use what the character learned earlier.

With sight, GMCP sends `Room.Info` with `visibility` set to `visible`.
Use `exit_details` as the full list. Only known destinations have `to`
and `cost` and appear in the older `exits` pairs. Clients should wait
for DD4 to confirm each direction, including the way back. Ignore
temporary and unstable directions when updating a map.
The only directional arrival kinds are `walk` and `climb`. An arrival
describes the transition into this room and can recur on a door update.

When the view goes away, `Room.Visibility` sends `{"visible":false}`
instead of a room. Natural sleep and meditation add `"camp":true`.
A sleep spell leaves the screen black. Neither message carries a room
name, location or exits. Stop the route and clear the live display. Leave the
saved map alone. Resume on the next valid `Room.Info`. Older clients
may keep displaying the last room. MSDP uses an empty name and exit
table and zero for the withheld room number. Its direction values are
O for open, C for closed or locked, W for a wall and ? for a sensed way.
Quest clues stay in the text. A missing target ID is no invitation to
guess a map marker from the name.

## Trying a route as an immortal

Ordinary walks count permanently for immortals too. Use `help maptest`
to try a route with a clean, temporary history. Try the
following with the Mud School layout installed and permission to use GOTO.

```text
goto 3700
maptest on
down
maptest status
maptest reset
maptest off
```

With normal vision the status should show two visited rooms, two observed
rooms and one directed link. Status also lists known routes out of your
current room. Type `maptest` on its own for the same report. Turning it on
again keeps your test map. Reset starts fresh where you're standing.
Use ordinary travel to test routes. Administrative commands such as AT,
GOTO, FORCE and TRANSFER don't earn discoveries. Your normal immortal
abilities still apply, so check HOLYLIGHT when testing darkness.

Only your test character sees this temporary history. It survives a
link loss while the character stays in the game. Turning it off or
quitting discards it. Saving never writes it to your permanent history.

## Recovering after a failed save

DD4 stages the character and vault together in the character's letter
directory. It finishes both files, syncs them and keeps the previous
versions as `.bak` and `.vault.bak`. A durable `.pending` marker authorises
publishing the staged files. If the game stops between the two renames,
the next load or save finishes the pair before using it. A `.next` file
without the marker never becomes active on its own. Leave these files
together. Don't compress individual files while the game is running.

A failed character save reports the problem. Check permissions, free space
and the logs. If the game can't finish a pending pair, resolve the storage
issue and retry using the same server version. If a file is incomplete
or a vault has no character, restore a consistent pair in an isolated copy
first. DD4 never automatically logs someone in using a backup password.
A character and a vault may each be gzip compressed. Keep only one active
form of each file. A compressed and uncompressed copy at once is ambiguous.

Map saves use a separate staged write, sync, byte comparison and atomic
rename. A missing or checksum-damaged snapshot with a valid backup
recovers that backup. The next save repairs the active file without
replacing the good backup with damaged bytes. Incompatible versions,
foreign owners or worlds, invalid structures and unreadable files are
preserved for investigation. When recovery isn't possible, ordinary play
continues with exploration disabled for that session. Check the server
log before restoring anything.

## Administrator checklist

1. **Back up the whole player tree.** Use a consistent filesystem snapshot
   or a stopped game. Include all letter directories, vaults, tables,
   pending files, the exploration tree and its backups. Make a private
   test extraction and verify it before release. Check the actual scheduled
   player archive includes these files. The pre-deployment archive covers
   the game software and published data. It doesn't contain player files.
   Keep player backup retention independent of release backup rotation.
2. **Rename a character offline.** Finish any pending save first. Move the
   pfile, vault and their backups to the new letter directory using the
   new capitalised name. Update the pfile's `Nm` line. Keep the same
   `*CharId`. Leave the exploration files in place. Review any other
   gameplay records keyed by name separately.
3. **Delete and recreate.** A confirmed in-game deletion removes the
   pfile, vault and local pair backups. The map files get a `.retired`
   suffix. A replacement gets a fresh ID. Retired files are private
   recovery copies. Review them under the player backup retention policy.
4. **Restore the original character.** Stop writes, preserve current files
   and verify which character owns the name. Recover the matching pfile and
   vault from one backup. Check the ID against the original. Keep any
   newer verified history belonging to that ID. To recover retired
   snapshots remove only the final `.retired` suffix after checking the
   active names are free. If a replacement already exists, resolve its
   name and identity separately. Don't combine the characters.
5. **Roll back the executable.** First finish pending saves, back up the
   whole player tree and record the identities privately. Older DD4 builds
   read `*CharId` as a comment and discard it on their next save. They
   leave the exploration files alone. During a rollback keep track of
   renames, creations and deletions. Before returning to this build, with
   the game stopped, restore only the single missing `*CharId` line under
   `#PLAYER` from a verified backup of the same character. Preserve the
   newer pfile contents and vault. Never infer ownership from a name alone.
   If the identity is uncertain or a different ID is present, preserve
   both histories for review. Rehearse this in a private copy first.

## Snapshot format and tests

Version 1 starts with the eight bytes `DD4EXP 00 01` (the last two are
binary), a 32-bit world ID, 32 ASCII hex characters for the owner, a
64-bit discovery revision and two 32-bit counts for rooms and areas.
The default `DD4_WORLD_ID` is 1. Assign distinct, stable build-time IDs to
independent worlds before collecting discoveries. A test clone must always
use a separate player directory.

Each sorted area has a byte-length key and a 32-bit room count. Each room
has two 32-bit values for vnum and generation, a byte for knowledge flags
and a byte for known directions. Each set direction bit has a 32-bit
destination index into this snapshot's own room table, in direction order.
Integers are big-endian. A SHA-256 digest covers everything preceding it.
The loader bounds the file and accepts up to 65,536 unique records. Client
data never goes directly into this format.

Run these checks on Linux from the repository root. Supply the five
private layouts. The optional second directory contains the full set of
temporary Builder exports for the maximum-size exercise.

The following commands require the local-only test suite, which is not tracked in Git.

```sh
make -C server/src -B
python3 server/tests/exploration.py /private/pilots
python3 server/tests/exploration.py /private/pilots /private/all
python3 server/tests/arrivals.py /private/pilots /private/all
```

The arrival checks cover text and protocol visibility with no layouts,
with the pilots and with the optional full export. The optional full
world adds scripted transfers in Arika's Bed & Breakfast and player deaths.

The tests boot disposable worlds, simulate interrupted writes and compare
saved identities, items and connections across new processes. They also
report local elapsed save times. Treat the timings as comparisons on the
machine running the test.
